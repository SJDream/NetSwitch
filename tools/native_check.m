#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if (argc != 2) return 2;
        NSData *input = [[NSString stringWithUTF8String:argv[1]] dataUsingEncoding:NSUTF8StringEncoding];
        NSDictionary *targets = [NSJSONSerialization JSONObjectWithData:input options:0 error:nil];
        NSURLSessionConfiguration *config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        config.timeoutIntervalForRequest = 18;
        config.timeoutIntervalForResource = 23;
        config.URLCredentialStorage = nil;
        config.HTTPCookieStorage = nil;
        config.URLCache = nil;
        NSURLSession *session = [NSURLSession sessionWithConfiguration:config];
        dispatch_group_t group = dispatch_group_create();
        NSMutableDictionary *results = [NSMutableDictionary dictionary];
        for (NSString *name in targets) {
            NSURL *url = [NSURL URLWithString:targets[name]];
            NSDate *start = [NSDate date];
            dispatch_group_enter(group);
            [[session dataTaskWithURL:url completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
                NSInteger code = [(NSHTTPURLResponse *)response statusCode];
                @synchronized (results) {
                    results[name] = @{@"status": @(code), @"error": @(error.code),
                                      @"size": @(data.length), @"seconds": @(-[start timeIntervalSinceNow])};
                }
                dispatch_group_leave(group);
            }] resume];
        }
        dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 26 * NSEC_PER_SEC));
        @synchronized (results) {
            NSData *json = [NSJSONSerialization dataWithJSONObject:results options:0 error:nil];
            fwrite(json.bytes, 1, json.length, stdout);
        }
        [session invalidateAndCancel];
    }
    return 0;
}
