#import <CoreWLAN/CoreWLAN.h>
#import <CoreLocation/CoreLocation.h>

// The SSID is case-sensitive. Alias text and the order of the preferred list
// never take part in matching. Keep the previous opaque key format readable.
static NSString *ssidKey(NSString *name) {
    if(!name.length || [name lengthOfBytesUsingEncoding:NSUTF8StringEncoding]>32 ||
       [name isEqual:@"<redacted>"] || [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound)return nil;
    return sha([@"netswitch.ssid.v1:" stringByAppendingString:name]);
}
static NSDictionary *parsePreferred(NSString *output) {
    NSMutableDictionary *names=[NSMutableDictionary dictionary];
    for(NSString *row in [output componentsSeparatedByString:@"\n"]){
        if(![row hasPrefix:@"\t"])continue;
        NSString *ssid=[row substringFromIndex:1];
        NSString *key=ssidKey(ssid);
        if(key)names[key]=ssid;
    }
    return names;
}
static NSDictionary *knownNetworksForDevice(NSString *device) {
    if(!device || [device isEqual:@"none"])return @{};
#ifdef NETSWITCH_TEST_FIXTURE
    return parsePreferred(@"Preferred networks on en0:\n\tDemo-Office\n\tDEMO-LAB\n\t家里\n\tTest Guest\n");
#else
    NSTask *t=[NSTask new];
    t.executableURL=[NSURL fileURLWithPath:@"/usr/sbin/networksetup"];
    t.arguments=@[@"-listpreferredwirelessnetworks",device];
    NSPipe *out=[NSPipe pipe];
    t.standardOutput=out;t.standardError=NSFileHandle.fileHandleWithNullDevice;
    if(![t launchAndReturnError:nil])return @{};
    NSData *data=[out.fileHandleForReading readDataToEndOfFile];[t waitUntilExit];
    return t.terminationStatus?@{}:parsePreferred([[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]);
#endif
}
static NSDictionary *knownWiFi(void) {return knownNetworksForDevice(wifiDevice);}
static NSArray *alphabeticalWiFi(NSDictionary *names) {
    return [names.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a,NSString *b){
        NSComparisonResult r=[names[a] localizedStandardCompare:names[b]];
        return r==NSOrderedSame?[a compare:b]:r;
    }];
}
static NSString *activeSSIDKey(void) {
#ifdef NETSWITCH_TEST_FIXTURE
    return ssidKey(@"家里");
#else
    NSString *ssid=[[CWWiFiClient.sharedWiFiClient interfaceWithName:wifiDevice] ssid];
    return ssidKey(ssid);
#endif
}
static NSArray *legacySSIDs(void) { return @[@"Demo-Office",@"DEMO-LAB"]; }

// macOS can attribute a command-line process to its parent instead of the
// authorized app. LaunchServices starts an independent, non-UI reader with
// the app's own identity. A profile change invalidates the short-lived cache.
static BOOL wifiKeyOK(NSString *key);
static NSString *wifiProfileToken(void) {
    NSDictionary *state=CFBridgingRelease(SCDynamicStoreCopyValue(NULL,(__bridge CFStringRef)[NSString stringWithFormat:@"State:/Network/Interface/%@/AirPort",wifiDevice]));
    NSString *profile=state[@"ProfileID"];
    if(![profile isKindOfClass:NSString.class] || !wifiKeyOK(profile.lowercaseString))return nil;
    return sha(profile.lowercaseString);
}
static NSURL *wifiTokenFile(void) {
    return [NSFileManager.defaultManager.temporaryDirectory URLByAppendingPathComponent:@"local.netswitch.wifi.active-wifi-v1"];
}
static BOOL rememberNetwork(NSString *profile,NSString *key) {
    if(!profile || ![profile isEqual:wifiProfileToken()])return NO;
    NSString *s=[NSString stringWithFormat:@"%@ %@ %.0f",profile,key?:@"-",NSDate.date.timeIntervalSince1970];
    return [s writeToURL:wifiTokenFile() atomically:YES encoding:NSUTF8StringEncoding error:nil];
}
static NSString *backgroundWiFiKey(void) {
    NSString *token=wifiProfileToken();
    NSString *direct=activeSSIDKey();
    if(direct)return direct;
    NSArray *stored=[readText(wifiTokenFile().path) componentsSeparatedByString:@" "];
    if(token && stored.count==3 && [stored[0] isEqual:token]){
        NSTimeInterval age=NSDate.date.timeIntervalSince1970-[stored[2] doubleValue];
        if(age>=0 && age<([stored[1] isEqual:@"-"]?15:90)){
            if(wifiKeyOK(stored[1]) && [token isEqual:wifiProfileToken()])return stored[1];
            return nil;
        }
    }
    NSString *base=NSFileManager.defaultManager.temporaryDirectory.path;
    NSString *dir=[base stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSFileManager *fm=NSFileManager.defaultManager;
    if(![fm createDirectoryAtPath:dir withIntermediateDirectories:NO attributes:@{NSFilePosixPermissions:@0700} error:nil])return nil;
    NSString *out=[dir stringByAppendingPathComponent:@"digest"];
    NSTask *launch=[NSTask new];
    launch.executableURL=[NSURL fileURLWithPath:@"/usr/bin/open"];
    launch.arguments=@[@"-gj",@"-n",@"--stdout",out,NSBundle.mainBundle.bundlePath,@"--args",@"--read-ssid"];
    launch.standardOutput=launch.standardError=NSFileHandle.fileHandleWithNullDevice;
    NSString *key=nil;
    if([launch launchAndReturnError:nil]){
        for(int i=0;i<40;i++){
            NSString *value=[readText(out) stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
            if(wifiKeyOK(value)){key=value;break;}
            if([value isEqual:@"-"] || (!launch.running && launch.terminationStatus!=0))break;
            usleep(50000);
        }
        if(launch.running)[launch terminate];
    }
    [fm removeItemAtPath:out error:nil];
    [fm removeItemAtPath:dir error:nil];
    if(token && ![token isEqual:wifiProfileToken()])return nil;
    rememberNetwork(token,key);
    return key;
}
