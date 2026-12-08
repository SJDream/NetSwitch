#import <NetFS/NetFS.h>

// A login agent also runs during maintenance wakes. Check the interactive
// console before probing networks and again immediately before mounting.
static BOOL shareSessionReady(void) {
    NSDictionary *session = CFBridgingRelease(CGSessionCopyCurrentDictionary());
    if (![session[(__bridge NSString *)kCGSessionOnConsoleKey] boolValue] ||
        ![session[(__bridge NSString *)kCGSessionLoginDoneKey] boolValue] ||
        [session[(__bridge NSString *)kCGSessionUserIDKey] unsignedIntValue] != getuid() ||
        [session[@"CGSSessionScreenIsLocked"] boolValue] ||
        CGDisplayIsAsleep(CGMainDisplayID())) return NO;

    struct timeval wake = {0};
    size_t size = sizeof(wake);
    if (sysctlbyname("kern.waketime", &wake, &size, NULL, 0) != 0) return NO;
    return time(NULL) - wake.tv_sec >= 15;
}

// Return codes shared with share-agent and share-probe. NetFS supplies the
// system's session/keychain credentials. Only an explicit click allows UI.
static int shareMountResult(int status) {
    switch (status) {
        case 0: case EEXIST: return 0;
        case EAUTH: case EACCES: case EPERM: case ENEEDAUTH:
        case ENETFSPWDNEEDSCHANGE: case ENETFSPWDPOLICY:
        case ENETFSACCOUNTRESTRICTED: case ENETFSNOAUTHMECHSUPP: return 2;
        case -128: return 3; // userCanceledErr
        default: return 1;
    }
}

static int mountBoundShare(NSString *key, NSString *ip, NSString *volume, BOOL automatic) {
    NSDictionary *binding = decodeShares(readText(shareFile))[key];
    if (!binding || ![binding[@"ip"] isEqual:ip] || ![binding[@"volume"] isEqual:volume] ||
        (automatic && ![binding[@"auto"] boolValue])) return 4;
    if (!shareRun(shareArgs(@"verify", binding), NULL)) return 4;
    if (automatic && !shareSessionReady()) return 4;

    NSURL *url = [NSURL URLWithString:smbAddress(binding)];
    NSMutableDictionary *options = [NSMutableDictionary dictionary];
    options[(__bridge NSString *)kNAUIOptionKey] =
        (__bridge NSString *)(automatic ? kNAUIOptionNoUI : kNAUIOptionAllowUI);
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block int result = 1;
    AsyncRequestID request = NULL;
    int error = NetFSMountURLAsync((__bridge CFURLRef)url, NULL, NULL, NULL,
        (__bridge CFMutableDictionaryRef)options, NULL, &request,
        dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0),
        ^(int status, AsyncRequestID requestID, CFArrayRef paths) {
            (void)requestID;
            (void)paths;
            result = shareMountResult(status);
            dispatch_semaphore_signal(done);
        });
    if (error && error != EEXIST) return shareMountResult(error);
    if (error == EEXIST) return [shareRun(shareArgs(@"status", binding), NULL) isEqual:@"yes"] ? 0 : 1;
    int seconds = automatic ? 45 : 180;
    if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, seconds * NSEC_PER_SEC))) {
        NetFSMountURLCancel(request);
        return 1;
    }
    if (!result && ![shareRun(shareArgs(@"status", binding), NULL) isEqual:@"yes"]) return 1;
    return result;
}
