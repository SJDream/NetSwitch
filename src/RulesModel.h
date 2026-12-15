#import <CommonCrypto/CommonDigest.h>
#import "RuleData.h"
#import "IPv4Rules.h"

static NSString *wifiDevice=@"en0";
static NSArray *jobPaths;
static NSString *routeTool = @"/Library/PrivilegedHelperTools/local.netswitch-network";
static NSString *ruleFile = @"/private/var/db/local.netswitch.rules";
static NSArray *groupKeys(void) { return @[@"site",@"studio",@"ai",@"default"]; }
static NSArray *groupNames(void) { return @[@"常用网站",@"墨刀",@"墨刀 AI",@"默认网络"]; }
static NSArray *periods(NSInteger index) { return index ? @[@60,@120,@300,@600] : @[@30,@60,@120,@300]; }
static NSArray *defaultChecks(void) { return @[@10,@20]; }
static NSArray *checkNames(void) { return @[L(@"路由检查间隔"),L(@"共享盘检查间隔")]; }
static NSNumber *checkSeconds(NSString *s) {
    if(!s.length || s.length>4 || [s hasPrefix:@"0"] ||
       [s rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789"] invertedSet]].location!=NSNotFound)
        return nil;
    NSInteger seconds=s.integerValue;
    return seconds>=5 && seconds<=3600 ? @(seconds) : nil;
}
static NSArray *installedChecks(void) {
#ifdef NETSWITCH_TEST_FIXTURE
    return defaultChecks();
#else
    NSArray *paths=jobPaths?:@[@"/Library/LaunchDaemons/local.netswitch.routes.plist",
                     @"/Users/sampleuser/Library/LaunchAgents/local.netswitch.mount.plist"];
    NSMutableArray *checks=[NSMutableArray array];
    for(NSString *path in paths) {
        NSDictionary *job=[NSDictionary dictionaryWithContentsOfFile:path];
        NSNumber *value=job[@"StartInterval"];
        if(![job[@"Label"] isEqual:path.lastPathComponent.stringByDeletingPathExtension] ||
           ![value isKindOfClass:NSNumber.class] || !checkSeconds(value.stringValue))return nil;
        [checks addObject:value];
    }
    return checks;
#endif
}
static NSString *periodName(NSNumber *seconds) {
    NSInteger sec = seconds.integerValue;
    return sec < 60 ? [NSString stringWithFormat:L(@"%ld 秒"),(long)sec] : [NSString stringWithFormat:L(@"%ld 分钟"),(long)(sec/60)];
}
static NSString *sha(NSString *s) {
    if(!s) return nil;
    NSData *b=[s dataUsingEncoding:NSUTF8StringEncoding];
    unsigned char bytes[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(b.bytes,(CC_LONG)b.length,bytes);
    NSMutableString *hex=[NSMutableString string];
    for (NSUInteger i=0; i<sizeof(bytes); i++) [hex appendFormat:@"%02x",bytes[i]];
    return hex;
}
static NSString *readText(NSString *path) {
    return [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil];
}
static NSString *currentRules(NSString **version) {
#ifdef NETSWITCH_TEST_FIXTURE
    if(version) *version=networkV2;
    return initialRules;
#else
    NSString *revision=sha(readText(routeTool));
    if(version) *version=revision;
    if ([revision isEqual:networkV2]) return initialRules;
    if ([revision isEqual:networkV3] || [revision isEqual:networkV40] || [revision isEqual:networkV42] || [revision isEqual:networkV43] || [revision isEqual:networkV44] || [revision isEqual:networkV45] || [revision isEqual:networkV46] || [revision isEqual:networkV47] || [revision isEqual:networkV55] || [revision isEqual:networkV54] || [revision isEqual:networkV53] || [revision isEqual:networkV52] || [revision isEqual:networkV51] || [revision isEqual:networkV4]) return readText(ruleFile);
    return nil;
#endif
}
static BOOL isProtected(NSString *host) {
    return [host rangeOfString:protectedPattern options:NSRegularExpressionSearch].location!=NSNotFound;
}
static NSString *canonicalName(NSString *line) {
    NSString *s=line.lowercaseString;
    if([s hasPrefix:@"https://"] || [s hasPrefix:@"http://"]) {
        NSURLComponents *url=[NSURLComponents componentsWithString:s];
        if(!url.host.length || url.user || url.password) return nil;
        s=url.host.lowercaseString;
        if([s containsString:@"*"] || [s containsString:@"/"])return nil;
    }
    NSString *ip=ipRule(s);
    if(ip)return displayIP(ip);
    if([s hasSuffix:@"."]) s=[s substringToIndex:s.length-1];
    if(!s.length || s.length>253) return nil;
    BOOL wildcard=[s hasPrefix:@"*."];
    NSString *domain=wildcard?[s substringFromIndex:2]:s;
    NSString *pattern=@"^([a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?[.])+[a-z]([a-z0-9-]{0,61}[a-z0-9])?$";
    return [domain rangeOfString:pattern options:NSRegularExpressionSearch].location==NSNotFound ? nil : s;
}
#import "KnownWiFi.h"
#import "Groups.h"

static NSArray *previousSettings(NSArray *fallback) {
    NSString *record=readText([ruleFile stringByAppendingString:@".previous"]);
    if(!record) {
        NSDictionary *legacy=checkedRules(readText([ruleFile stringByAppendingString:@".bak"]));
        return legacy && fallback ? @[legacy,fallback] : nil;
    }
    NSRange end=[record rangeOfString:@"\n"];
    if(end.location==NSNotFound)return nil;
    NSArray *head=[[record substringToIndex:end.location] componentsSeparatedByString:@" "];
    if(head.count!=3 || ![head[0] isEqual:@"checks"])return nil;
    NSNumber *r=checkSeconds(head[1]), *m=checkSeconds(head[2]);
    NSDictionary *values=checkedRules([record substringFromIndex:NSMaxRange(end)]);
    return values && r && m ? @[values,@[r,m]] : nil;
}
static NSString *saveScript(NSString *rev, NSString *old, NSString *next, NSArray *before, NSArray *after) {
    if(before.count!=2 || after.count!=2)return nil;
    for(NSNumber *n in [before arrayByAddingObjectsFromArray:after])
        if(![n isKindOfClass:NSNumber.class] || !checkSeconds(n.stringValue))return nil;
    NSString *payload=[[next dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0];
    NSString *command=[NSString stringWithFormat:@"/bin/zsh -fc %@ NetSwitchSettings %@ %@ %@ %@ %@ %@ %@ %@",shellQuote(saveRulesCode),shellQuote(rev),sha(old),shellQuote(payload),sha(next),before[0],before[1],after[0],after[1]];
    NSMutableArray *pieces=[NSMutableArray array];
    for(NSUInteger i=0;i<command.length;i+=8000) {
        NSString *part=[command substringWithRange:NSMakeRange(i,MIN((NSUInteger)8000,command.length-i))];
        [pieces addObject:[NSString stringWithFormat:@"\"%@\"",appleQuote(part)]];
    }
    NSString *prompt=[before isEqual:after] ? L(@"保存网络分流配置并备份上一版。") : L(@"保存检查间隔并重新载入已开启且间隔有变化的任务。不会弹出共享盘。");
    if([rev isEqual:networkV55] && [old isEqual:next] && [before isEqual:after])
        prompt=L(@"更新分流后台以支持 DNS 异常回退，保留现有配置和备份。");
    return [NSString stringWithFormat:@"with timeout of 120 seconds\ndo shell script (%@) with prompt \"%@\" with administrator privileges\nend timeout",[pieces componentsJoinedByString:@" & "],prompt];
}
