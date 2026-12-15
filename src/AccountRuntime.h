// Runtime substitution is limited to typed, context-escaped values. Never
// substitute account data into shell syntax or re-expand replacement text.
#import <pwd.h>

static BOOL accountMode;
static NSString *accountDB, *accountSupport, *accountInstall;
static NSString *installRules, *accountHelper, *accountAgent, *routeJobXML, *agentJobXML;

static NSArray<NSString *> *wirelessDevices(void) {
#ifdef NETSWITCH_TEST_FIXTURE
    return @[@"en7"];
#else
    NSMutableOrderedSet *devices=[NSMutableOrderedSet orderedSet];
    NSArray *interfaces=CFBridgingRelease(SCNetworkInterfaceCopyAll());
    for(id item in interfaces){
        SCNetworkInterfaceRef interface=(__bridge SCNetworkInterfaceRef)item;
        if(![(__bridge NSString *)SCNetworkInterfaceGetInterfaceType(interface) isEqual:(__bridge NSString *)kSCNetworkInterfaceTypeIEEE80211])continue;
        NSString *name=(__bridge NSString *)SCNetworkInterfaceGetBSDName(interface);
        if(name && [name rangeOfString:@"^en[0-9]{1,4}\\z" options:NSRegularExpressionSearch].location!=NSNotFound)
            [devices addObject:name];
    }
    return devices.array;
#endif
}

static BOOL needsSetup(void) {
#ifdef NETSWITCH_TEST_FIXTURE
    return accountMode;
#else
    return accountMode && ![NSFileManager.defaultManager fileExistsAtPath:[accountDB stringByAppendingPathComponent:@"config.device"]];
#endif
}

#if !NETSWITCH_PROFILE_BUILD
static NSString *bindTemplate(NSString *source,NSDictionary *values) {
    static NSRegularExpression *token;
    static dispatch_once_t once;
    dispatch_once(&once,^{token=[NSRegularExpression regularExpressionWithPattern:@"@[A-Z_]+@" options:0 error:nil];});
    NSMutableString *result=[source mutableCopy];
    for(NSTextCheckingResult *match in [[token matchesInString:source options:0 range:NSMakeRange(0,source.length)] reverseObjectEnumerator]){
        NSString *key=[source substringWithRange:NSMakeRange(match.range.location+1,match.range.length-2)];
        if(!values[key])return nil;
        [result replaceCharactersInRange:match.range withString:values[key]];
    }
    return result;
}
static void payload(NSMutableDictionary *values,NSString *key,NSString *text){
    values[[key stringByAppendingString:@"_DATA"]]=[[text dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0];
    values[[key stringByAppendingString:@"_SHA"]]=sha(text);
}
static BOOL configureAccount(uid_t uid,NSString *home,NSString *device,NSString *rules){
    if(!uid || ![home hasPrefix:@"/"] || [home isEqual:@"/"] ||
       [home rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound ||
       !device || [device rangeOfString:@"^(en[0-9]{1,4}|none)\\z" options:NSRegularExpressionSearch].location==NSNotFound)return NO;
    NSString *prefix=[NSString stringWithFormat:@"local.netswitch.u%u",uid];
    NSString *xml=[[[home stringByReplacingOccurrencesOfString:@"&" withString:@"&amp;"]
        stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"] stringByReplacingOccurrencesOfString:@">" withString:@"&gt;"];
    NSMutableDictionary *v=[@{@"UID":@(uid).stringValue,@"HOME":shellQuote(home),@"XML_HOME":xml,@"WIFI":device} mutableCopy];
    accountMode=YES;
    wifiDevice=device;
    accountDB=[@"/private/var/db" stringByAppendingPathComponent:prefix];
    accountSupport=[home stringByAppendingPathComponent:[NSString stringWithFormat:@"Library/Application Support/NetSwitchSupport/u%u",uid]];
    routeTool=[NSString stringWithFormat:@"/Library/PrivilegedHelperTools/%@-network",prefix];
    ruleFile=[accountDB stringByAppendingPathComponent:@"config.rules"];
    shareFile=[accountDB stringByAppendingPathComponent:@"config.shares"];
    mountTool=[accountSupport stringByAppendingPathComponent:@"netswitch-mount"];
    jobPaths=@[[NSString stringWithFormat:@"/Library/LaunchDaemons/%@.routes.plist",prefix],
               [home stringByAppendingPathComponent:[NSString stringWithFormat:@"Library/LaunchAgents/%@.mount.plist",prefix]]];
    accountHelper=bindTemplate(routeTemplate,v);
    accountAgent=bindTemplate(agentTemplate,v);
    routeJobXML=bindTemplate(routeJobTemplate,v);
    agentJobXML=bindTemplate(agentJobTemplate,v);
    if(!accountHelper || !accountAgent || !routeJobXML || !agentJobXML)return NO;
    initialRules=portableRules;
    installRules=rules?:initialRules;
    if(rules && !checkedRules(installRules))return NO;
    payload(v,@"HELPER",accountHelper);
    payload(v,@"AGENT",accountAgent);
    payload(v,@"ROUTES_PLIST",routeJobXML);
    payload(v,@"MOUNT_PLIST",agentJobXML);
    payload(v,@"INITIAL",initialRules);
    payload(v,@"SETUP_RULES",installRules);
    networkV4=v[@"HELPER_SHA"];
    networkV55=sha(bindTemplate(uplinkRouteTemplate,v));
    if (!networkV55) return NO;
    v[@"HELPER_UPLINK_SHA"]=networkV55;
    networkV54=sha(bindTemplate(ipRouteTemplate,v));
    if (!networkV54) return NO;
    v[@"HELPER_IP_SHA"]=networkV54;
    networkV53=sha(bindTemplate(dnsRouteTemplate,v));
    if (!networkV53) return NO;
    v[@"HELPER_DNS_SHA"]=networkV53;
    networkV52=sha(bindTemplate(wildcardRouteTemplate,v));
    if (!networkV52) return NO;
    v[@"HELPER_WILDCARD_SHA"]=networkV52;
    networkV51=sha(bindTemplate(previousRouteTemplate,v));
    if (!networkV51) return NO;
    v[@"HELPER_PREVIOUS_SHA"]=networkV51;
    mountCurrent=v[@"AGENT_SHA"];
    mountV50=sha(bindTemplate(previousAgentTemplate,v));
    if (!mountV50) return NO;
    v[@"AGENT_PREVIOUS_SHA"]=mountV50;
    core=bindTemplate(switchTemplate,v);
    saveRulesCode=bindTemplate(ruleSaveTemplate,v);
    saveSharesCode=bindTemplate(shareSaveTemplate,v);
    shareProbe=bindTemplate(probeTemplate,v);
    hostsCode=bindTemplate(hostsTemplate,v);
    accountInstall=bindTemplate(setupTemplate,v);
    return core && saveRulesCode && saveSharesCode && shareProbe && hostsCode && accountInstall;
}

static NSString *loginHome(void) {
    struct passwd *entry=getpwuid(getuid());
    return entry && entry->pw_dir ? [NSString stringWithUTF8String:entry->pw_dir] : nil;
}
static BOOL prepareAccount(void) {
    NSString *file=[NSString stringWithFormat:@"/private/var/db/local.netswitch.u%u/config.device",getuid()];
    NSString *saved=[readText(file) stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    return configureAccount(getuid(),loginHome(),saved?:wirelessDevices().firstObject?:@"none",nil);
}
static BOOL rememberReader(void) {
    NSString *exe=NSBundle.mainBundle.executablePath;
    if(![exe hasSuffix:@".app/Contents/MacOS/NetworkSwitch"] ||
       [exe rangeOfCharacterFromSet:NSCharacterSet.newlineCharacterSet].location!=NSNotFound)return NO;
    NSString *file=[accountSupport stringByAppendingPathComponent:@"reader"];
    NSString *line=[exe stringByAppendingString:@"\n"];
    return [readText(file) isEqual:line] || [line writeToFile:file atomically:YES encoding:NSUTF8StringEncoding error:nil];
}
#endif
