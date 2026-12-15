#define NETSWITCH_TEST_FIXTURE 1
#define main switch_main
#import "NetworkSwitch.m"
#undef main

#if !NETSWITCH_PROFILE_BUILD
static void require(BOOL ok,NSString *why){
    if(!ok){NSLog(@"FAILED %@",why);exit(1);}
}
static void checkAuthorization(NSString *script){
    NSDictionary *error=nil;
    require(script && [[[NSAppleScript alloc] initWithSource:script] compileAndReturnError:&error],@"authorization syntax");
}
static void pump(void){
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.45]];
}
@interface FirstRun : SwitchPanel
@end
@implementation FirstRun
- (void)refresh:(id)sender {}
- (NSString *)authorizeHome:(NSString *)action {abort();}
@end
#endif
int main(int argc,const char **argv){
    @autoreleasepool {
#if !NETSWITCH_PROFILE_BUILD
        selectLanguage(@"en");
        require(!configureAccount(0,@"/",@"en7",nil),@"reject root");
        require(!configureAccount(725,@"/Users/sampleuser",@"en7;exit",nil),@"reject invalid interface");
        require(configureAccount(725,@"/Volumes/Test & O'Brien/@UID@",@"en7",nil),@"configure first account");
        require([accountAgent containsString:@"O'\\''Brien/@UID@"] && [agentJobXML containsString:@"Test &amp; O'Brien/@UID@"],@"single pass context quoting");
        NSString *prior=ruleFile,*priorSHA=networkV4;
        require(configureAccount(812,@"/Users/sampleuser",@"none",nil) &&
                ![prior isEqual:ruleFile] && ![priorSHA isEqual:networkV4],@"isolated users");
        require(configureAccount(725,@"/Users/sampleuser",@"en7",nil),@"portable runtime");
        require([encodeShares(@{}) isEqual:@"shares1\n"] && checkedRules(initialRules)!=nil,@"empty shares and canonical rules");
        require(shareMountResult(EAUTH)==2 && shareMountResult(EACCES)==2 &&
                shareMountResult(-128)==3 && shareMountResult(ETIMEDOUT)==1 &&
                shareMountResult(0)==0, @"NetFS result mapping");
        NSDictionary *scripts=@{@"setup":accountInstall,@"route":accountHelper,@"route55":bindTemplate(uplinkRouteTemplate,@{@"UID":@"725",@"HOME":shellQuote(@"/Users/sampleuser"),@"WIFI":@"en7"}),
            @"route54":bindTemplate(ipRouteTemplate,@{@"UID":@"725",@"HOME":shellQuote(@"/Users/sampleuser"),@"WIFI":@"en7"}),@"route53":bindTemplate(dnsRouteTemplate,@{@"UID":@"725",@"HOME":shellQuote(@"/Users/sampleuser"),@"WIFI":@"en7"}),@"route52":bindTemplate(wildcardRouteTemplate,@{@"UID":@"725",@"HOME":shellQuote(@"/Users/sampleuser"),@"WIFI":@"en7"}),@"route51":bindTemplate(previousRouteTemplate,@{@"UID":@"725",@"HOME":shellQuote(@"/Users/sampleuser"),@"WIFI":@"en7"}),@"agent":accountAgent,@"previous":bindTemplate(previousAgentTemplate,@{@"UID":@"725",@"HOME":shellQuote(@"/Users/sampleuser"),@"WIFI":@"en7"}),
            @"routes.plist":routeJobXML,@"mount.plist":agentJobXML,@"rules":initialRules,@"switch":core,
            @"save":saveRulesCode,@"shares":saveSharesCode,@"probe":shareProbe,@"hosts":hostsCode};
        if(argc==2){
            for(NSString *key in scripts){
                NSString *file=[@(argv[1]) stringByAppendingPathComponent:key];
                require([scripts[key] writeToFile:file atomically:YES encoding:NSUTF8StringEncoding error:nil],@"write fixture");
            }
            return 0;
        }
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
        for(NSString *choice in @[@"zh-Hans",@"zh-Hant",@"en"]){
            selectLanguage(choice);
            checkAuthorization(authorizationScript(@"install"));
            checkAuthorization(authorizationScript(@"routes-on"));
            checkAuthorization(saveScript(networkV4,initialRules,initialRules,defaultChecks(),defaultChecks()));
            checkAuthorization(shareSaveScript(@"shares1\n",@"shares1\n",@"off",defaultChecks()));
            checkAuthorization(hostsAuthorization(nil,nil,nil));
            FirstRun *panel=[FirstRun new];
            [panel buildWindow]; [panel.window makeKeyAndOrderFront:nil];
            [panel render:@[@"off",@"off",@"no",@"no",@"—"]];
            require([panel.configButton.title isEqual:L(@"开始设置…")] && !panel.rowSwitches[0].enabled,@"first-run affordance");
            [panel showConfig:nil];pump();
            NSWindow *sheet=panel.window.attachedSheet;
            require(sheet && [sheet.defaultButtonCell.title isEqual:L(@"取消")],@"setup defaults to cancel");
            NSPopUpButton *scope=(NSPopUpButton *)[sheet.contentView viewWithTag:302];
            require(scope && scope.numberOfItems==5 && !scope.selectedItem.representedObject,@"setup offers known networks and wildcard");
            if(getenv("NETSWITCH_PREVIEWS")){
                NSView *view=sheet.contentView.superview;
                NSBitmapImageRep *rep=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
                [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
                NSBitmapImageRep *canvas=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:rep.pixelsWide pixelsHigh:rep.pixelsHigh bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
                [NSGraphicsContext saveGraphicsState];
                NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:canvas];
                NSRect r=NSMakeRect(0,0,rep.pixelsWide,rep.pixelsHigh);
                [[NSColor colorWithWhite:0.96 alpha:1] setFill]; NSRectFill(r);
                [rep drawInRect:r fromRect:NSMakeRect(0,0,rep.size.width,rep.size.height) operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:NO hints:nil];
                [NSGraphicsContext restoreGraphicsState];
                NSString *file=[NSString stringWithFormat:@".build/previews/setup-%@.png",choice];
                require([[canvas representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:file atomically:YES],@"first-run capture");
            }
            [sheet.defaultButtonCell performClick:nil];pump();
            require(!panel.window.attachedSheet && !panel.busy,@"cancel setup without authorization");
            [panel.window orderOut:nil];
        }
        NSLog(@"PASS first-run overview, cancel and localized authorization in all languages");
#endif
    }
    return 0;
}
