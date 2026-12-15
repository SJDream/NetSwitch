#define NETSWITCH_TEST_FIXTURE 1
#define main switch_main
#import "NetworkSwitch.m"
#undef main
@interface Preview : SwitchPanel
@property (strong) NSAlert *sheet;
@property (copy) NSString *intent;
@end
@implementation Preview
- (void)refresh:(id)sender { }
- (void)persistShares:(NSString *)s {self.intent=s;}
- (void)apply:(NSString *)action { self.intent = action; }
- (void)present:(NSAlert *)alert choices:(NSArray<NSString *> *)actions {
    self.sheet=alert;
    [super present:alert choices:actions];
}
@end
static void check(BOOL condition,NSString *reason) {
    if(!condition){NSLog(@"FAILED %@",reason); exit(1);}
}
static void waitUI(void) {
    NSDate *until=[NSDate dateWithTimeIntervalSinceNow:0.36];
    do {
        NSEvent *e=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES];
        if(e) [NSApp sendEvent:e];
    } while (until.timeIntervalSinceNow>0);
}
static void save(NSView *v,NSString *file) {
    [v layoutSubtreeIfNeeded];
    NSBitmapImageRep *rep=[v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
    NSBitmapImageRep *sheet=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:rep.pixelsWide pixelsHigh:rep.pixelsHigh bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:sheet];
    NSRect r=NSMakeRect(0,0,rep.pixelsWide,rep.pixelsHigh);
    [[NSColor colorWithWhite:0.96 alpha:1] setFill]; NSRectFill(r);
    [rep drawInRect:r fromRect:NSMakeRect(0,0,rep.size.width,rep.size.height) operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:NO hints:nil];
    [NSGraphicsContext restoreGraphicsState];
    [[sheet representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@".build/previews/panel-%@.png",file] atomically:YES];
}
static void confirm(Preview *p,NSUInteger idx, NSString *expected,NSString *file) {
    waitUI();
    NSAlert *a=p.sheet;
    check(a!=nil && p.window.attachedSheet==a.window,@"missing confirmation sheet");
    NSLog(@"%@ | %@ | default %@",a.messageText,[[a.buttons valueForKey:@"title"] componentsJoinedByString:@" / "],a.window.defaultButtonCell.title);
    check([a.buttons.firstObject.title isEqual:@"取消"] && a.window.defaultButtonCell==a.buttons.firstObject.cell,@"unexpected default action");
    if(file)save(a.window.contentView.superview,file);
    p.intent=nil;
    if(idx>10){
        BOOL esc=idx==53;
        NSString *key=esc?@"\033":@"\r";
        NSEvent *e=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:a.window.windowNumber context:nil characters:key charactersIgnoringModifiers:key isARepeat:NO keyCode:(unsigned short)idx];
        [NSApp sendEvent:e];
    }else [a.buttons[idx] performClick:nil];
    waitUI();
    check(!p.window.attachedSheet,@"sheet still open");
    check((!expected && !p.intent) || [p.intent isEqual:expected],@"incorrect action");
    p.sheet=nil;
}
#import "check-languages.h"

static Preview *shareSelectionPanel(void) {
    Preview *panel=[Preview new];
    [panel buildWindow];
    NSString *office=ssidKey(@"Demo-Office"), *guest=ssidKey(@"Test Guest");
    panel.shareNames=@{office:@"Demo-Office", guest:@"Test Guest"};
    panel.devices=@{office:@"en0", guest:@"en0"};
    panel.bindings=@{office:initialLegacyBindings(knownWiFi(),YES,@20)[office]};
    panel.onlineKeys=@{office:@"192.168.8.1"};
    [panel rebuildShareMenu];
    return panel;
}

static BOOL shareSelected(Preview *panel, NSString *key) {
    return [panel.shareKey isEqual:key] && [panel.shareMenu.selectedItem.representedObject isEqual:key];
}

static void checkShareSelection(void) {
    NSUserDefaults *defaults=NSUserDefaults.standardUserDefaults;
    NSString *preference=shareNetworkPreference;
    id previous=[defaults objectForKey:preference];
    [defaults removeObjectForKey:preference];
    Preview *panel=shareSelectionPanel();
    NSString *office=ssidKey(@"Demo-Office"), *guest=ssidKey(@"Test Guest");
    check(shareSelected(panel,office),@"first open selects the online binding");
    [panel.shareMenu selectItemAtIndex:[panel.shareMenu indexOfItemWithRepresentedObject:guest]];
    [NSApp sendAction:panel.shareMenu.action to:panel.shareMenu.target from:panel.shareMenu];
    check(shareSelected(panel,guest),@"select offline guest network");
    [panel.window performClose:nil];

    NSTask *relaunch=[NSTask new];
    relaunch.executableURL=NSBundle.mainBundle.executableURL;
    relaunch.arguments=@[@"--check-restored-share"];
    check([relaunch launchAndReturnError:nil],@"launch a fresh panel process");
    [relaunch waitUntilExit];
    check(relaunch.terminationStatus==0,@"relaunch restores the last selected network");

    NSDictionary *names=panel.shareNames;
    panel.shareNames=@{office:names[office]};
    [panel rebuildShareMenu];
    check(shareSelected(panel,office),@"missing selection falls back to an available network");
    panel.shareNames=@{};
    panel.bindings=@{};
    [panel rebuildShareMenu];
    check(panel.shareKey==nil && panel.shareMenu.selectedItem==nil,@"empty inventory clears the displayed selection");
    panel.shareNames=names;
    [panel rebuildShareMenu];
    check(shareSelected(panel,guest),@"refresh recovers the preference when the network returns");
    if(previous) [defaults setObject:previous forKey:preference];
    else [defaults removeObjectForKey:preference];
    NSLog(@"PASS shared drive network selection across launch, offline and missing networks");
}

int main(int argc, const char *argv[]){
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
        if(argc==2 && !strcmp(argv[1],"--check-restored-share")) {
            check(shareSelected(shareSelectionPanel(),ssidKey(@"Test Guest")),@"fresh process restores offline guest");
            return 0;
        }
        checkShareSelection();
        if(argc==2 && !strcmp(argv[1],"--share-selection-only")) return 0;
        checkLanguages();
        if (getenv("LANGUAGES_ONLY")) return 0;
        Preview *p=[Preview new];[p buildWindow];
        NSDictionary *wifi=@{@"id":@"wifi",@"name":@"Wi-Fi",@"device":@"en0"};
        NSDictionary *usb=@{@"id":@"usb",@"name":@"iPad USB",@"device":@"en21"};
        NSDictionary *lan=@{@"id":@"lan",@"name":@"USB LAN",@"device":@"en17"};
        NSDictionary *snapshot=@{@"online":@[usb,wifi],@"order":@[@"usb",@"lan",@"wifi",@"vpn"],@"location":@"home"};
        p.networks=snapshot;
        check([preferredOrder(snapshot,snapshot,wifi) isEqual:@[@"wifi",@"usb",@"lan",@"vpn"]],@"stable service order");
        check(!preferredOrder(snapshot,snapshot,lan) && !preferredOrder(snapshot,@{},wifi),@"offline/stale selections");
        check(hasGateway(@{@"InterfaceName":@"en0",@"Router":@"192.168.60.2",@"Addresses":@[@"192.168.60.8"]},@"en0"),@"address and router");
        check(!hasGateway(@{@"InterfaceName":@"en0",@"Router":@"192.168.60.2",@"Addresses":@[@"169.254.2.2"]},@"en0"),@"link local");
        p.shareChecks=defaultChecks();
        NSString *key=ssidKey(@"Demo-Office");
        NSDictionary *known=knownWiFi();
        NSDictionary *migrated=initialLegacyBindings(known,YES,@20);
        NSDictionary *manual=@{key:initialLegacyBindings(known,NO,@20)[key]};
        p.shareKey=key;
        p.bindings=@{key:migrated[key]};
        p.shareNames=known;p.devices=@{key:@"en0"};p.onlineKeys=@{key:@"192.168.8.1"};
        [p.shareMenu addItemWithTitle:@"Demo-Office  ·  在线"];
        [p render:@[@"on",@"on",@"yes",@"yes",@"en21"]];
        NSString *data=encodeShares(p.bindings);
        check([decodeShares(data) isEqual:p.bindings] && !decodeShares([data stringByAppendingString:@"bad"]),@"share codec");
        check(!validSMB(@"1.2.3.4",@"bad") && !validSMB(@"10.0.0.1",@"../bad") && validSMB(@"172.30.2.1",@"Work"),@"private IP + share");
        NSDictionary *err=nil;
        check([[[NSAppleScript alloc] initWithSource:shareSaveScript(nil,data,@"off",defaultChecks())] compileAndReturnError:&err],@"compile share install");
        check(migrated.count==2 && !migrated[@"office"] && [decodeShares(encodeShares(migrated)) isEqual:migrated],@"two migrated shares");
        for(NSString *ssid in legacySSIDs()){
            NSDictionary *v=migrated[ssidKey(ssid)];
            check([v[@"name"] isEqual:ssid] && [v[@"auto"] boolValue] && [v[@"period"] integerValue]==20 && [smbAddress(v) isEqual:@"smb://192.168.50.20/workfiles"],@"preserve workfiles");
        }
        check(!initialLegacyBindings(@{},YES,@20).count,@"no guessing or overwriting");
        check(![ssidKey(@"Demo-Office") isEqual:ssidKey(@"DEMO-OFFICE")],@"case-sensitive match");
        NSDictionary *disabled=initialLegacyBindings(known,NO,@37);
        check(![disabled[ssidKey(@"DEMO-LAB")][@"auto"] boolValue] && [disabled[ssidKey(@"Demo-Office")][@"period"] integerValue]==37,@"off stays off");
        NSLog(@"PASS share codec, two known networks, migration, authorization");
        [p.window makeKeyAndOrderFront:nil];waitUI();save(p.window.contentView,@"preview");
        check(p.networkMenu.numberOfItems==2 && [p.networkMenu.title isEqual:@"iPad USB"],@"two connected services");
        for(NSSwitch *control in p.rowSwitches)check(control.state==NSControlStateValueOn && control.enabled,@"active switch");
        [p.networkMenu selectItemAtIndex:1];[p chooseNetwork:p.networkMenu];
        check([p.networkMenu.title isEqual:@"iPad USB"],@"preserve until confirmed");
        confirm(p,0,nil,@"network");
        [p.networkMenu selectItemAtIndex:1];[p chooseNetwork:p.networkMenu];confirm(p,1,@"network",nil);
        [p.rowSwitches[0] performClick:nil];confirm(p,36,nil,@"disable");
        [p toggleRow:p.rowSwitches[0]];confirm(p,1,@"routes-off",nil);
        [p.shareSettings performClick:nil];confirm(p,0,nil,@"share-form");
        [p toggleRow:p.rowSwitches[1]];confirm(p,1,encodeShares(manual),@"per-network");
        [p toggleRow:p.rowSwitches[2]];confirm(p,53,nil,@"eject");
        [p toggleRow:p.rowSwitches[2]];confirm(p,1,@"eject",nil);
        [p.window performClose:nil];
        check(!p.window.visible && !p.window.attachedSheet,@"window close must skip confirmation");
        [p.window makeKeyAndOrderFront:nil];
        [p render:@[@"off",@"on",@"no",@"yes",@"en21"]];
        check(!p.rowSwitches[0].state && p.rowSwitches[1].state && !p.rowSwitches[2].state,@"independent rows");
        save(p.home,@"mount-only");
        [p toggleRow:p.rowSwitches[0]];confirm(p,1,@"routes-on",nil);
        [p render:@[@"off",@"off",@"no",@"no",@"en0"]];
        p.bindings=manual;
        [p renderShare:nil];
        [p toggleRow:p.rowSwitches[1]];confirm(p,1,data,nil);
        p.onlineKeys=@{};[p renderShare:nil];check(!p.rowSwitches[2].enabled && p.rowSwitches[1].enabled,@"offline guard");
        p.onlineKeys=@{key:@"192.168.8.1"};[p renderShare:nil];
        [p toggleRow:p.rowSwitches[2]];confirm(p,1,@"connect",nil);
        [p render:@[@"off",@"off",@"no",@"yes",@"en0"]];
        check(!authorizationScript(@"release-route") && !authorizationScript(@"share-route"),@"retired manual gateway controls");
        p.shareRaw=encodeShares(manual);p.needsBackendUpdate=p.needsMigration=YES;
        [p confirmMigration:nil];confirm(p,0,nil,nil);
        [p confirmMigration:nil];confirm(p,1,p.shareRaw,nil);
        p.needsBackendUpdate=p.needsMigration=NO;
        p.networks=@{@"online":@[lan]};
        [p render:@[@"on",@"off",@"yes",@"yes",@"en17"]];
        check([p.networkMenu.title isEqual:@"USB LAN"] && p.networkMenu.numberOfItems==1,@"newly attached ethernet");
        [p render:@[@"on",@"off",@"yes",@"yes",@"utun2"]];
        check(!p.networkMenu.selectedItem.enabled && [p.networkMenu.title isEqual:@"VPN"],@"VPN status");
        p.networks=@{@"online":@[]};[p render:@[@"off",@"off",@"no",@"no",@"—"]];
        check(!p.networkMenu.enabled,@"no selectable connection");
        [p render:nil];
        check(!p.rowSwitches[0].enabled && !p.rowSwitches[1].enabled && !p.rowSwitches[2].enabled,@"unavailable state");
        check([p applicationShouldTerminate:NSApp]==NSTerminateNow,@"quit must skip confirmation");
        check([p applicationShouldTerminateAfterLastWindowClosed:NSApp],@"last window should exit the panel");
        check([p.dismissButton.title isEqual:@"关闭窗口"],@"close button title");
        [p.dismissButton performClick:nil];
        check(!p.window.visible && !p.window.attachedSheet,@"close button must skip confirmation");
        NSLog(@"PASS direct close via window, close button and quit");
        NSLog(@"PASS independent switches, share actions, service choice, cancellation, fallback and stale state");
        [p.window orderOut:nil];
    }
    return 0;
}
