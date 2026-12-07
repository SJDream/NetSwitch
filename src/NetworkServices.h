#import <SystemConfiguration/SystemConfiguration.h>
#import <Security/Authorization.h>

// Keep the complete order, including disconnected and disabled services. Only
// enabled interfaces with a current address and a router can be selected.
static BOOL hasGateway(NSDictionary *state, NSString *device) {
    if(![state[@"InterfaceName"] isEqual:device] || ![state[@"Router"] length])return NO;
    for(NSString *ip in state[@"Addresses"]){
        NSString *addr=ip.lowercaseString;
        if(addr.length && ![addr hasPrefix:@"169.254."] && ![addr hasPrefix:@"fe80:"] &&
           ![addr isEqual:@"0.0.0.0"] && ![addr isEqual:@"::"])return YES;
    }
    return NO;
}
static NSDictionary *serviceSnapshot(SCNetworkSetRef set) {
    if(!set)return nil;
    NSArray *order=[(__bridge NSArray *)SCNetworkSetGetServiceOrder(set) copy];
    NSString *location=(__bridge NSString *)SCNetworkSetGetSetID(set);
    if(!order.count || !location)return nil;
    NSArray *services=CFBridgingRelease(SCNetworkSetCopyServices(set));
    SCDynamicStoreRef store=SCDynamicStoreCreate(NULL,CFSTR("NetSwitch"),NULL,NULL);
    if(!store || !services){if(store)CFRelease(store);return nil;}
    NSMutableDictionary *available=[NSMutableDictionary dictionary];
    for(id object in services){
        SCNetworkServiceRef service=(__bridge SCNetworkServiceRef)object;
        if(!SCNetworkServiceGetEnabled(service))continue;
        SCNetworkInterfaceRef interface=SCNetworkServiceGetInterface(service);
        NSString *dev=interface?(__bridge NSString *)SCNetworkInterfaceGetBSDName(interface):nil;
        NSString *sid=(__bridge NSString *)SCNetworkServiceGetServiceID(service);
        NSString *name=(__bridge NSString *)SCNetworkServiceGetName(service);
        if(!dev.length || !sid || [dev hasPrefix:@"utun"] || [dev hasPrefix:@"ppp"] || [dev hasPrefix:@"lo"])continue;
        for(NSString *family in @[@"IPv4",@"IPv6"]){
            NSString *key=[NSString stringWithFormat:@"State:/Network/Service/%@/%@",sid,family];
            NSDictionary *state=CFBridgingRelease(SCDynamicStoreCopyValue(store,(__bridge CFStringRef)key));
            if(!hasGateway(state,dev))continue;
            available[sid]=@{@"id":sid,@"device":dev,@"name":name.length?name:dev};
            break;
        }
    }
    CFRelease(store);
    NSMutableArray *online=[NSMutableArray array];
    for(NSString *sid in order)if(available[sid])[online addObject:available[sid]];
    return @{@"location":location,@"order":order,@"online":online};
}
static NSDictionary *connectedServices(void) {
    SCPreferencesRef prefs=SCPreferencesCreate(NULL,CFSTR("NetSwitch"),NULL);
    if(!prefs)return nil;
    SCNetworkSetRef set=SCNetworkSetCopyCurrent(prefs);
    NSDictionary *result=serviceSnapshot(set);
    if(set)CFRelease(set);
    CFRelease(prefs);
    return result;
}
static NSArray *preferredOrder(NSDictionary *before, NSDictionary *current, NSDictionary *choice) {
    if(![before isEqual:current] || ![current[@"online"] containsObject:choice])return nil;
    NSMutableArray *order=[current[@"order"] mutableCopy];
    NSString *sid=choice[@"id"];
    if(![order containsObject:sid] || [NSSet setWithArray:order].count!=order.count)return nil;
    [order removeObject:sid];
    [order insertObject:sid atIndex:0];
    return order;
}
static NSString *setPreferredService(NSDictionary *snapshot, NSDictionary *selected) {
    AuthorizationRef auth=NULL;
    AuthorizationItem item={"system.preferences.network",0,NULL,0};
    AuthorizationRights rights={1,&item};
    OSStatus status=AuthorizationCreate(&rights,NULL,kAuthorizationFlagInteractionAllowed |
        kAuthorizationFlagExtendRights | kAuthorizationFlagPreAuthorize,&auth);
    if(status!=errAuthorizationSuccess)return status==errAuthorizationCanceled?@"":L(@"未取得网络设置授权，已保留原顺序。");
    SCPreferencesRef prefs=SCPreferencesCreateWithAuthorization(NULL,CFSTR("NetSwitch"),NULL,auth);
    NSString *error=L(@"无法锁定系统网络设置，请稍后重试。");
    if(prefs && SCPreferencesLock(prefs,false)){
        SCNetworkSetRef set=SCNetworkSetCopyCurrent(prefs);
        NSArray *next=preferredOrder(snapshot,serviceSnapshot(set),selected);
        NSArray *prior=snapshot[@"order"];
        if(!next)error=L(@"连接或系统设置在确认期间发生了变化，请刷新后重选。");
        else if([next isEqual:prior])error=nil;
        else if(!SCNetworkSetSetServiceOrder(set,(__bridge CFArrayRef)next) || !SCPreferencesCommitChanges(prefs))
            error=L(@"无法保存网络服务顺序，请核对系统网络设置。");
        else if(!SCPreferencesApplyChanges(prefs)){
            BOOL restored=SCNetworkSetSetServiceOrder(set,(__bridge CFArrayRef)prior) &&
                SCPreferencesCommitChanges(prefs) && SCPreferencesApplyChanges(prefs);
            error=restored?L(@"无法应用新顺序，已恢复原设置。"):L(@"无法应用或恢复网络顺序，请在系统设置中核对网络服务顺序。");
        } else error=nil;
        if(set)CFRelease(set);
        SCPreferencesUnlock(prefs);
    }
    if(prefs)CFRelease(prefs);
    AuthorizationFree(auth,kAuthorizationFlagDefaults);
    return error;
}
