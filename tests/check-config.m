#define main switch_main
#define NETSWITCH_TEST_FIXTURE 1
#import "NetworkSwitch.m"
#undef main
@interface GroupDrag : NSObject
@property (strong) NSTableView *draggingSource;
@property (strong) NSPasteboard *draggingPasteboard;
@end
@implementation GroupDrag
@end
@interface Preview : SwitchPanel
@property (strong) NSAlert *sheet;
@property (copy) NSString *intent;
@property (copy) NSArray *savedChecks;
@property (copy) NSString *errorText;
@end
@implementation Preview
- (void)saveDraft:(NSString *)text checks:(NSArray *)checks { self.intent=text; self.savedChecks=checks; }
- (void)message:(NSString *)head detail:(NSString *)detail { self.errorText=detail; }
- (void)refresh:(id)sender { }
- (void)performHosts:(NSString *)next {self.intent=next?:@"flush";}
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
static void clickSheet(Preview *p, int i) {
    waitUI();
    check(p.window.attachedSheet==p.sheet.window && p.sheet!=nil,@"sheet missing");
    check(p.sheet.window.defaultButtonCell==p.sheet.buttons.firstObject.cell,@"incorrect default button");
    if([p.sheet.accessoryView viewWithTag:101])i=1-i;
    [p.sheet.buttons[i] performClick:nil]; waitUI();
    check(!p.window.attachedSheet,@"still attached"); p.sheet=nil;
}
int main(void) {
    @autoreleasepool {
        NSString *version=networkV2;
        NSString *raw=initialRules;
        NSArray *data=checkedRules(raw)[@"lists"];
        NSUInteger siteCount=[data[0] count];
        check(siteCount>=7 && [data[1] count]==24 && [data[2] count]==4 && [data[3] count]==41,@"expected group counts");
        for (NSString *s in @[@"foo", @"-test.com", @"*", @"*.cn", @"a.*.cn", @"*test.cn", @"*.*.test.cn", @"*.127.0.0.1", @"*..test.cn", @"foo.com;echo", @"a b.com", @"127.0.0.1", @"https://a@b.com/", @"a.123", @"abc.com:33"]) check(!canonicalName(s),s);
        check([canonicalName(@"https://EXAMPLE.COM:8080/path?q=2#x") isEqual:@"example.com"],@"host extraction");
        check([canonicalName(@"*.WeiXin.QQ.com.") isEqual:@"*.weixin.qq.com"],@"canonical wildcard");
        check(matchesPattern(@"*.weixin.qq.com",@"mp.weixin.qq.com") && matchesPattern(@"*.weixin.qq.com",@"long.open.weixin.qq.com")
              && !matchesPattern(@"*.weixin.qq.com",@"weixin.qq.com") && !matchesPattern(@"*.weixin.qq.com",@"notweixin.qq.com"),@"suffix boundaries");
        NSMutableDictionary *model=[checkedRules(raw) mutableCopy];
        NSMutableArray *rows=[data mutableCopy];
        model[@"lists"]=rows;
        NSString *problem=nil;NSInteger badGroup=0;
        rows[0]=@[@"*.weixin.qq.com",@"weixin.qq.com",@"https://MP.weixin.qq.com/path",@"news.eu.weixin.qq.com",@"notweixin.qq.com"];
        NSString *compact=encodeRules(model,NO,&problem,&badGroup);
        NSDictionary *decoded=checkedRules(compact);
        NSArray *match=decoded[@"matches"][@"site"][@"*.weixin.qq.com"];
        check([match containsObject:@"mp.weixin.qq.com"] && [match containsObject:@"long.open.weixin.qq.com"] &&
              [match containsObject:@"news.eu.weixin.qq.com"] && ![match containsObject:@"weixin.qq.com"] &&
              [decoded[@"lists"][0] count]==3 && [compact containsString:@"host weixin.qq.com\n"] &&
              [compact isEqual:encodeRules(decoded,NO,&problem,&badGroup)],@"compact preset, URL and custom round trip");
        check([changes(checkedRules(raw),decoded) containsString:@"news.eu.weixin.qq.com"],@"review expanded names");
        model[@"source"]=decoded;
        rows[0]=@[@"*.weixin.qq.com"];
        check([encodeRules(model,NO,&problem,&badGroup) containsString:@"news.eu"],@"retained custom host");
        rows[0]=@[@"*.unknown.invalid"];
        check(!encodeRules(model,NO,&problem,&badGroup) && [problem containsString:@"*.unknown.invalid"],@"no silent empty pattern");
        for(NSArray *bad in @[@[@"*.google.com"],@[@"*.weixin.qq.com",@"*.qq.com"],@[@"*.qq.com",@"*.QQ.com."]]){
            rows[0]=bad;
            check(!encodeRules(model,NO,&problem,&badGroup),@"protected and overlapping wildcards");
        }
        rows[0]=@[@"*.example.net",@"a.example.net",@"b.c.example.net"];
        NSString *small=encodeRules(model,NO,&problem,&badGroup);
        check([small containsString:@"host *.example.net a,b.c\n"] && checkedRules(small),@"relative labels");
        check(!checkedRules([small stringByReplacingOccurrencesOfString:@" a,b.c\n" withString:@" a,,b.c\n"]),@"reject empty prefix");
        NSLog(@"PASS wildcard boundaries, compact storage, custom members, preview, protection and rejection");
        for(NSString *invalid in @[@"0.0.0.0",@"255.255.255.255",@"224.1.2.3",@"169.254.1.2",@"100.64.0.1",
             @"198.19.1.1",@"10.0.0.256",@"10.00.0.1",@"10.0.1",@"10.*.1.*",@"192.168.*",@"*.*.*.*",
             @"192.168.1.2/24",@"192.168.0.0/15",@"172.16.0.0/11",@"203.0.113.*",@"10.0.0.0/0",
             @"10.0.0.1:80",@"10.0.0.0/08",@"10.0.0.0/33",@"::1",@"https://192.168.*.*/"])
            check(!canonicalName(invalid),invalid);
        check([canonicalName(@"10.1.2.3/32") isEqual:@"10.1.2.3"] &&
              [canonicalName(@"172.16.0.0/12") isEqual:@"172.16.0.0/12"] &&
              [canonicalName(@"192.168.50.0/24") isEqual:@"192.168.50.*"],@"private CIDR");
        rows[0]=@[@"192.168.*.*",@"10.*.*.*",@"https://203.0.113.8:8443/path",@"*.example.net",@"test.example.net"];
        rows[3]=[data[3] arrayByAddingObject:@"192.168.40.5"];
        NSString *mixed=encodeRules(model,NO,&problem,&badGroup);
        NSDictionary *restored=checkedRules(mixed);
        check([mixed containsString:@"ip 192.168.0.0/16\nip 10.0.0.0/8\nip 203.0.113.8\nhost *.example.net"] &&
              [restored[@"lists"][0][0] isEqual:@"192.168.*.*"] &&
              [mixed isEqual:encodeRules(restored,NO,&problem,&badGroup)],@"mixed round trip");
        check([changes(checkedRules(raw),restored) hasPrefix:@"两种策略重复，优先走默认网络\n192.168.40.5"],@"subnet exception preview");
        NSMutableArray *anyGroups=[model[@"groups"] mutableCopy];
        anyGroups[0]=groupWithScope(anyGroups[0],anyScope());
        model[@"groups"]=anyGroups;
        check([changes(checkedRules(raw),checkedRules(encodeRules(model,NO,&problem,&badGroup))) containsString:@"包括公共网络"],@"warn about any Wi-Fi");
        check(!checkedRules([mixed stringByReplacingOccurrencesOfString:@"ip 10." withString:@"host 10."]),@"typed rows");
        rows[0]=@[@"10.1.*.*",@"10.1.0.0/16"];
        check(!encodeRules(model,NO,&problem,&badGroup) && badGroup==0,@"duplicate notation rejected");
        NSLog(@"PASS IPv4 validation, LAN ranges, mixed storage, exclusions and duplicate rules");
        NSString *new=[raw stringByReplacingOccurrencesOfString:@"30 300" withString:@"120 600"];
        NSString *src=saveScript(version,raw,new,defaultChecks(),@[@17,@37]);
        NSDictionary *err=nil;
        NSAppleScript *ap=[[NSAppleScript alloc] initWithSource:src];
        check([ap compileAndReturnError:&err],[err description]);
        NSRange begin=[src rangeOfString:@"do shell script "];
        NSRange end=[src rangeOfString:@" with prompt " options:NSBackwardsSearch];
        NSString *expression=[src substringWithRange:NSMakeRange(NSMaxRange(begin),end.location-NSMaxRange(begin))];
        check([expression hasPrefix:@"(\""] && [expression hasSuffix:@"\")"],@"expected string expression");
        NSAppleScript *stringOnly=[[NSAppleScript alloc] initWithSource:[@"return " stringByAppendingString:expression]];
        NSString *reconstructed=[stringOnly executeAndReturnError:&err].stringValue;
        NSString *expected=[NSString stringWithFormat:@"/bin/zsh -fc %@ NetSwitchSettings %@ %@ %@ %@ 10 20 17 37",shellQuote(saveRulesCode),shellQuote(version),sha(raw),shellQuote([[new dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0]),sha(new)];
        check([reconstructed isEqual:expected],@"script transport changed the bytes");
        NSLog(@"PASS saved configuration codec, hostname checks, V2 fixture, authorization compilation");
        if(getenv("MODEL_ONLY")) return 0;
        [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];[NSApp finishLaunching];
        check(groupIcons().count == 204 && [NSSet setWithArray:groupIcons()].count == 204, @"distinct icon keys");
        for (NSString *key in groupIcons()) {
            check([key rangeOfString:@"^[a-z0-9.]{1,40}$" options:NSRegularExpressionSearch].location != NSNotFound, key);
            NSImage *image = groupIconImage(key);
            check(image.isValid && image.size.width > 0 && image.size.height > 0, key);
        }
        NSLog(@"PASS 204 valid offline icons and storage identifiers");
        Preview *p=[Preview new]; [p buildWindow]; [p render:@[@"on",@"on",@"yes",@"yes",@"en21"]];
        [p.window makeKeyAndOrderFront:nil];waitUI();save(p.window.contentView,@"v3home");
        [p.hostsButton performClick:nil];waitUI();
        check(p.hostsPage && ![p hostsDirty] && !p.hostsSave.enabled,@"hosts closed over clean draft");
        NSString *sample=[p.hostsBaseline stringByAppendingString:@"192.168.1.30 design.test alias.test # 中文\n2001:db8::3 v6.test\n"];
        check(!hostsIssue(sample) && hostsIssue(@"127.0.0.1 localhost\n") && hostsIssue([sample stringByAppendingString:@"1.2.3.999 invalid\n"]) && hostsIssue([sample stringByAppendingString:@"1.2.3.4 localhost\n"]),@"hosts validation");
        check([[[NSAppleScript alloc] initWithSource:hostsAuthorization(p.hostsBaseline,sample,@"/tmp/NetSwitch draft's/data")] compileAndReturnError:&err],@"hosts authorization compiles");
        check([[[NSAppleScript alloc] initWithSource:hostsAuthorization(nil,nil,nil)] compileAndReturnError:&err],@"DNS flush authorization compiles");
        p.hostsEditor.string=sample;[p updateHostsState];
        check(p.hostsSave.enabled && [p hostsDirty],@"hosts dirty");save(p.hostsPage,@"hosts");
        [p flushHosts:nil];clickSheet(p,1);check([p.intent isEqual:@"flush"] && [p hostsDirty],@"refresh preserves draft");p.intent=nil;
        [p previewHosts:nil];clickSheet(p,0);check(!p.intent && [p hostsDirty],@"cancel save");
        [p previewHosts:nil];clickSheet(p,1);check([p.intent isEqual:sample],@"mocked hosts save");p.intent=nil;
        [p leaveHosts:nil];clickSheet(p,0);check([p hostsDirty],@"guard unsaved hosts");
        [p restoreHosts:nil];clickSheet(p,1);check([p.hostsEditor.string isEqual:readHosts(YES)],@"load backup as draft");
        [p reloadHosts:nil];clickSheet(p,1);check(![p hostsDirty],@"clean reload");
        [p leaveHosts:nil];check(!p.hostsPage && p.window.contentView==p.home,@"leave hosts");
        NSLog(@"PASS hosts read, validate, preview, mock save, flush, discard and restore");
        [p.configButton performClick:nil];waitUI();check(p.config!=nil,@"view");
        save(p.window.contentView,@"config");
        check(!p.messagingButton.hidden,@"messaging presets available");
        [p.messagingButton performClick:nil];waitUI();
        check(p.editing && p.groups.count==6 && p.activeGroup==4 && p.messagingButton.hidden,@"messaging draft");
        check([p.navRows[6][@"label"] isEqual:@"微信(105)"] && [p.navRows[7][@"label"] isEqual:@"企业微信(57)"],@"messaging entries");
        [p.editBtn performClick:nil];waitUI();
        NSString *msgRules=[p.pending copy];
        check(checkedRules(msgRules)!=nil && [msgRules containsString:@"host long.weixin.qq.com\n"] && [msgRules containsString:@"host work.weixin.qq.com\n"],@"messaging round trip");
        check([[[NSAppleScript alloc] initWithSource:saveScript(networkV42,raw,msgRules,defaultChecks(),defaultChecks())] compileAndReturnError:&err],@"messaging authorization");
        clickSheet(p,0);
        [p displayRules:checkedRules(msgRules) editing:NO];
        check(p.messagingButton.hidden,@"no duplicate presets");
        NSString *old=[msgRules stringByReplacingOccurrencesOfString:@" any\n" withString:@" office\n"];
        check([wifiScope(checkedRules(old)[@"groups"][4]) isEqual:importedScope()] && ![upgradeGroupRows(old) containsString:@" office"],@"import only, exact legacy SSIDs");
        check(!encodeScope(@{@"office":@"old"}) && !decodeScope(@"office"),@"never encode or match old token");
        p.baseline=msgRules;
        [p displayRules:checkedRules(msgRules) editing:NO];p.activeGroup=4;[p selectGroup:nil];
        check(!p.wifiButton.hidden && [wifiScope(p.groups[4]) isEqual:anyScope()],@"presets default to any");
        [p.wifiButton performClick:nil];waitUI();
        WiFiPicker *wifi=(WiFiPicker *)p.sheet.accessoryView;
        NSString *home=ssidKey(@"家里");
        check(wifi.boxes.count==4 && !wifi.boxes[@"office"] && [wifi.selection isEqual:anyScope()],@"current network opt in only");
        wifi.mode.selectedSegment=1;[wifi validateChoice:nil];
        check(!p.sheet.buttons[1].enabled,@"no empty selection");
        [wifi.boxes[ssidKey(@"Demo-Office")] performClick:nil];[wifi.boxes[home] performClick:nil];
        wifi.search.stringValue=@"demo";[wifi filter:nil];
        check(wifi.boxes.count==2 && wifi.boxes[ssidKey(@"DEMO-LAB")] && wifi.boxes[ssidKey(@"Demo-Office")],@"case insensitive search");
        check(wifi.selection.count==2,@"search keeps hidden selections");
        wifi.search.stringValue=@"";
        [wifi reload:nil];waitUI();
        check([wifi.selection[home] isEqual:@"家里"] && wifi.selection.count==2,@"refresh keeps choices");
        save(p.sheet.window.contentView.superview,@"wifi-scope");
        clickSheet(p,1);
        check(p.editing && wifiScope(p.groups[4]).count==2 && wifiScope(p.groups[5]).count==1,@"select for one");
        save(p.window.contentView,@"wifi-groups");
        [p.editBtn performClick:nil];waitUI();
        NSString *scopedRules=[p.pending copy];
        check([scopedRules hasPrefix:@"v3 "] && [wifiScope(checkedRules(scopedRules)[@"groups"][4])[home] isEqual:@"家里"],@"scope persistence");
        check([changes(checkedRules(msgRules),checkedRules(scopedRules)) containsString:@"家里"],@"scope preview");
        check(!checkedRules([scopedRules stringByReplacingOccurrencesOfString:home withString:@"fake"]),@"reject invalid key");
        check([[[NSAppleScript alloc] initWithSource:saveScript(networkV43,msgRules,scopedRules,defaultChecks(),defaultChecks())] compileAndReturnError:&err],@"4.3 upgrade script");
        clickSheet(p,0);
        [p.wifiButton performClick:nil];waitUI();wifi=(WiFiPicker *)p.sheet.accessoryView;
        [wifi.boxes[ssidKey(@"Demo-Office")] performClick:nil];[wifi.applyAll performClick:nil];clickSheet(p,1);
        for(NSDictionary *g in p.groups){
            if([g[@"network"] isEqual:@"wifi"])check([wifiScope(g) isEqual:@{home:@"家里"}],@"apply scope across groups");
            else check(!g[@"wifiScope"],@"default group unchanged");
        }
        p.activeGroup=3;[p selectGroup:nil];check(p.wifiButton.hidden,@"default group protected");
        p.activeGroup=0;[p selectGroup:nil];[p.wifiButton performClick:nil];clickSheet(p,0);
        check(wifiScope(p.groups[0]).count==1 && wifiScope(p.groups[0])[home]!=nil,@"cancel picker");
        [p.wifiButton performClick:nil];waitUI();wifi=(WiFiPicker *)p.sheet.accessoryView;
        wifi.mode.selectedSegment=0;[wifi validateChoice:nil];
        check([wifi.selection isEqual:anyScope()] && !wifi.boxes[home].enabled,@"any Wi-Fi mode");
        save(p.sheet.window.contentView.superview,@"any-wifi");clickSheet(p,1);
        check([wifiScope(p.groups[0]) isEqual:anyScope()] && wifiScope(p.groups[1])[home],@"any mode one group");
        [p.editBtn performClick:nil];waitUI();
        check([p.pending containsString:@" any\n"] && checkedRules(p.pending) && !checkedRules([p.pending stringByReplacingOccurrencesOfString:@" any\n" withString:@" any,office\n"]),@"any codec");
        clickSheet(p,0);
        p.baseline=raw;
        NSLog(@"PASS multi-Wi-Fi picker, per-group and bulk changes, cancel, legacy and v3 model");

        [p displayRules:checkedRules(raw) editing:NO];
        p.activeGroup=0; [p selectGroup:nil];
        NSString *wiredKey=@"net-11111111-1111-1111-1111-111111111111";
        NSString *usbKey=@"net-22222222-2222-2222-2222-222222222222";
        for(NSString *key in @[wiredKey,usbKey]) {
            [p.wifiButton performClick:nil];waitUI();wifi=(WiFiPicker *)p.sheet.accessoryView;
            [wifi.outlet selectItemAtIndex:[wifi.outlet indexOfItemWithRepresentedObject:key]];
            [wifi validateChoice:nil];
            check(wifi.wirelessInfo.hidden && !wifi.wiredInfo.hidden && wifi.accept.enabled,@"select wired service");
            clickSheet(p,1);
            check([p.groups[p.activeGroup][@"network"] isEqual:key] && !p.groups[p.activeGroup][@"wifiScope"],@"apply service to one group");
            p.activeGroup=1;[p selectGroup:nil];
        }
        [p.editBtn performClick:nil];waitUI();
        NSString *multiRules=p.pending;
        NSDictionary *multi=checkedRules(multiRules);
        check([multiRules hasPrefix:@"v6 30 300 standard\n"] && [multi[@"groups"][0][@"network"] isEqual:wiredKey] &&
              [multi[@"groups"][1][@"network"] isEqual:usbKey] && [multi[@"groups"][2][@"network"] isEqual:@"wifi"],@"three-link round trip");
        check(!checkedRules([multiRules stringByReplacingOccurrencesOfString:wiredKey withString:@"net-en5"]) &&
              !checkedRules([multiRules stringByReplacingOccurrencesOfString:@"standard" withString:@"unknown"]),@"reject invalid service bindings");
        clickSheet(p,0);
        [p displayRules:multi editing:NO];p.activeGroup=0;[p selectGroup:nil];
        [p.wifiButton performClick:nil];waitUI();wifi=(WiFiPicker *)p.sheet.accessoryView;
        check([wifi.outlet.selectedItem.representedObject isEqual:wiredKey],@"restore service on reopen");
        [wifi.outlet selectItemAtIndex:0];[wifi validateChoice:nil];clickSheet(p,1);
        check([p.groups[0][@"network"] isEqual:@"wifi"] && wifiScope(p.groups[0])[@"any"] &&
              [p.groups[1][@"network"] isEqual:usbKey],@"return to Wi-Fi without changing tethering");
        NSLog(@"PASS per-group Ethernet, USB tethering, reopening and Wi-Fi rollback");

        [p displayRules:checkedRules(raw) editing:NO];
        p.activeGroup=0;[p selectGroup:nil];
        NSLog(@"PASS WeChat and WeCom import, preview, serialization and duplicate protection");
        NSTextView *view=p.pages[0].documentView;
        check(!view.editable && !p.editing,@"unexpected edit access");
        check(p.navRows.count==4 && [p.navRows[0][@"label"] isEqual:[NSString stringWithFormat:@"常用网站(%lu)",(unsigned long)siteCount]] && [p.navRows[1][@"label"] isEqual:@"墨刀(24)"] && [p.navRows[2][@"label"] isEqual:@"墨刀 AI(4)"] && [p.navRows[3][@"label"] isEqual:@"默认网络(41)"],@"parenthesized counts");
        [p focusSearch:nil];p.search.stringValue=@"weixin";[p updateSidebar];waitUI();
        check(p.navRows.count==4,@"across two groups");[p searchAction:p.search];
        check(p.activeGroup==1 && [[(NSTextView *)p.pages[1].documentView string] substringWithRange:[(NSTextView *)p.pages[1].documentView selectedRange]].length==16,@"jump to match");waitUI();save(p.config,@"sidebar-search");
        [p.sidebar selectRowIndexes:[NSIndexSet indexSetWithIndex:3] byExtendingSelection:NO];
        check(p.activeGroup==2,@"jump to second result");
        p.search.stringValue=@"not-a-match.invalid";[p updateSidebar];
        check(p.navRows.count==0 && !p.emptySearch.hidden,@"no matches");
        p.search.stringValue=@"常用";[p updateSidebar];[p searchAction:p.search];check(p.activeGroup==0,@"search by title");
        p.search.stringValue=@"IMAGES.MODAO";[p updateSidebar];[p searchAction:p.search];
        check([ [view.string substringWithRange:view.selectedRange] isEqual:@"images.modao.cc"],@"case insensitive search");
        p.search.stringValue=@"";[p updateSidebar];
        [p.editBtn performClick:nil];waitUI();
        check([ [view.string substringWithRange:view.selectedRange] isEqual:@"images.modao.cc"],@"carry selection into edit");
        check(view.editable && !p.editBtn.enabled && p.editing,@"editing");
        check([p.checkBaseline isEqual:defaultChecks()] && p.checkFields[0].enabled,@"defaults and input");
        p.activeGroup=4;[p selectGroup:nil];
        check(p.fallbackMenu.enabled && p.fallbackMenu.indexOfSelectedItem==0,@"default fallback for old and new profiles");
        [p.fallbackMenu selectItemAtIndex:1];[p selectGroup:nil];check([p hasEdits],@"fallback alone marks draft dirty");
        save(p.config,@"extra-policy");
        [p editOrSave:nil];waitUI();
        NSString *expanded=[p.pending copy];
        check([expanded hasPrefix:@"v4 30 300 cn\n"] && [checkedRules(expanded)[@"extraCN"] boolValue] && !checkedRules([expanded stringByReplacingOccurrencesOfString:@" cn\n" withString:@" all\n"]),@"valid v4 opt-in only");
        check([changes(checkedRules(raw),checkedRules(expanded)) containsString:@"未匹配流量"],@"preview names change");clickSheet(p,0);
        [p.fallbackMenu selectItemAtIndex:0];[p selectGroup:nil];check(![p hasEdits],@"default rollback");
        check(p.wifiDNSButton.enabled && !p.wifiDNSButton.state,@"split DNS defaults off");
        [p.wifiDNSButton performClick:nil];check([p hasEdits] && p.editBtn.enabled,@"DNS alone marks draft dirty");
        [p editOrSave:nil];waitUI();
        NSString *dnsRules=[p.pending copy];
        check([dnsRules hasPrefix:@"v5 30 300 dns\n"] && [checkedRules(dnsRules)[@"wifiDNS"] boolValue] &&
              ![checkedRules(dnsRules)[@"extraCN"] boolValue] && [changes(checkedRules(raw),checkedRules(dnsRules)) containsString:@"DNS"],@"DNS preview and persistence");
        clickSheet(p,0);
        [p.fallbackMenu selectItemAtIndex:1];[p selectGroup:nil];
        [p editOrSave:nil];waitUI();
        check([p.pending hasPrefix:@"v5 30 300 cn-dns\n"] && [checkedRules(p.pending)[@"extraCN"] boolValue] &&
              [checkedRules(p.pending)[@"wifiDNS"] boolValue],@"independent policy flags");
        clickSheet(p,0);
        [p.fallbackMenu selectItemAtIndex:0];[p.wifiDNSButton performClick:nil];
        check(![p hasEdits],@"cancel DNS settings");
        NSLog(@"PASS split DNS default, edit, preview, policy combinations and rollback");
        NSLog(@"PASS fallback policy default, opt-in, preview, persistence and cancel");
        for(NSString *bad in @[@"0",@"4",@"3601",@"-5",@"5.5",@" 20",@"20秒",@"",@"007"]) {
            p.errorText=nil;
            p.checkFields[0].stringValue=bad;
            [p controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification object:p.checkFields[0]]];
            [p editOrSave:nil];
            check(p.errorText.length && p.activeGroup==4 && !p.window.attachedSheet,@"invalid interval");
        }
        p.checkFields[0].stringValue=@"17";
        check(p.checkFields.count==1,@"no global mount interval");
        [p controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification object:p.checkFields[0]]];
        check(p.editBtn.enabled && [p hasEdits],@"interval-only change");
        waitUI();save(p.config,@"intervals");
        [p editOrSave:nil];waitUI();
        NSTextView *diff=(NSTextView *)[(NSScrollView *)p.sheet.accessoryView documentView];
        check([diff.string containsString:@"10 秒 → 17 秒"] && ![diff.string containsString:@"共享盘检查间隔"],@"delta");
        check(![p.sheet.informativeText containsString:@"更新路由脚本"],@"no migration for interval-only save");
        save(p.sheet.window.contentView.superview,@"interval-confirm");
        clickSheet(p,0);check(!p.intent && [p hasEdits],@"cancel timer preview");
        [p editOrSave:nil];clickSheet(p,1);
        check([p.savedChecks isEqual:@[@17,@20]] && [p.intent isEqual:initialRules],@"timer-only mock save");
        p.intent=nil;
        [p revertDraft:p.resetBtn];clickSheet(p,1);
        check(![p hasEdits] && [p.checkFields[0].stringValue isEqual:@"10"] ,@"timer defaults");
        p.activeGroup=0;[p selectGroup:nil];
        NSLog(@"PASS manual seconds, timer-only preview, cancel, restore and mocked save");
        NSString *text=[view.string copy];
        NSMutableArray *batch=[NSMutableArray array];
        for(int i=0;i<180;i++) [batch addObject:[NSString stringWithFormat:@"node-%03d.example.cn",i]];
        view.string=[batch componentsJoinedByString:@"\n"];
        [p selectGroup:nil];
        check([p.groupTitle.stringValue isEqual:@"常用网站(180)"],@"three-digit count");
        p.search.stringValue=@"node-"; [p updateSidebar];
        check(p.navRows.count==181,@"all matches");
        [p.sidebar scrollRowToVisible:180];
        [p.sidebar selectRowIndexes:[NSIndexSet indexSetWithIndex:180] byExtendingSelection:NO];
        check([[view.string substringWithRange:view.selectedRange] isEqual:@"node-179.example.cn"],@"jump to final match");
        [p control:p.search textView:view doCommandBySelector:@selector(cancelOperation:)];
        check(!p.search.stringValue.length && p.navRows.count==4,@"escape");
        NSLog(@"PASS 180 entries, final search match, escape and live count");
        view.string=@"192.168.*.*";
        [p selectGroup:nil];
        check(p.expandBtn.hidden && [p.hint.stringValue containsString:@"192.168.*.*"],@"IP wildcard is not a domain");
        [p editOrSave:nil];waitUI();
        check([p.pending containsString:@"ip 192.168.0.0/16\n"],@"LAN rule preview");
        clickSheet(p,0);
        p.search.stringValue=@"192.168.25.7"; [p updateSidebar]; [p searchAction:p.search];
        check([[view.string substringWithRange:view.selectedRange] isEqual:@"192.168.*.*"],@"find IP within range");
        p.search.stringValue=@"";
        view.string=@"192.168.*.*\n*.weixin.qq.com\nmp.weixin.qq.com"; [p selectGroup:nil];
        [p.expandBtn performClick:nil];
        check([view.string hasPrefix:@"192.168.*.*\n"] && [view.string containsString:@"mp.weixin.qq.com"] &&
              p.expandBtn.hidden,@"domain expansion preserves IP ranges");
        NSLog(@"PASS LAN editor, preview, search and selective expansion");
        view.string=@"*.weixin.qq.com\nmp.weixin.qq.com";
        [p selectGroup:nil];[p editOrSave:nil];waitUI();
        check([p.pending containsString:@"host *.weixin.qq.com "] &&
              [[(NSTextView *)[(NSScrollView *)p.sheet.accessoryView documentView] string] containsString:@"mp.weixin.qq.com"],@"wildcard sheet");
        clickSheet(p,0);
        check([view.string containsString:@"mp.weixin.qq.com"],@"preview cancel preserves input");
        [p.expandBtn performClick:nil];
        check([view.string containsString:@"long.open.weixin.qq.com"] && ![view.string containsString:@"*."] && p.expandBtn.hidden,@"expand in draft");
        [p displayRules:decoded editing:NO];
        p.search.stringValue=@"news.eu.weixin";[p updateSidebar];[p searchAction:p.search];
        check([[view.string substringWithRange:view.selectedRange] isEqual:@"*.weixin.qq.com"],@"find compacted domain");
        p.search.stringValue=@"";
        [p displayRules:checkedRules(raw) editing:YES];
        for(NSString *s in @[@"bad", @"https://images.modao.cc/",@"google.com",@"test.googleapis.com"]){
            view.string=[text stringByAppendingFormat:@"\n%@",s];
            [p selectGroup:nil];p.errorText=nil; [p editOrSave:nil];
            check(p.errorText.length && !p.window.attachedSheet,s);p.activeGroup=0;
        }
        view.string=[text stringByAppendingString:@"\nhttps://App.Example.cn/team"];[p selectGroup:nil];
        check([p.navRows[0][@"label"] isEqual:[NSString stringWithFormat:@"常用网站(%lu)",(unsigned long)siteCount+1]],@"live count");
        p.search.stringValue=@"example.cn";[p updateSidebar];[p searchAction:p.search];
        check([view.string containsString:@"cdn-release.modao.cc"] && [view.string containsString:@"App.Example.cn"],@"draft retained");
        p.search.stringValue=@"";[p updateSidebar];
        [p.settingsButton performClick:nil];check(p.activeGroup==4,@"frequency page");[p.frequencies[0] selectItemAtIndex:1];[p selectGroup:nil];
        p.checkFields[0].stringValue=@"47";[p selectGroup:nil];
        waitUI();save(p.config,@"freq");
        check(p.editBtn.enabled && [p hasEdits],@"changed state");
        [p.editBtn performClick:nil];waitUI();
        check([p.pending containsString:@"host app.example.cn\n"] && [p.pending hasPrefix:@"v3 60 300"],@"normalize and change");
        save(p.sheet.window.contentView.superview,@"diff");
        clickSheet(p,0);check(!p.intent && [p hasEdits],@"cancel save");
        [p editOrSave:nil];clickSheet(p,1);check([p.intent isEqual:p.pending] && [p.savedChecks isEqual:@[@47,@20]],@"combined mock save");
        [p dismiss:nil];clickSheet(p,0);check([p hasEdits],@"cancel closing");
        [p revertDraft:p.resetBtn];clickSheet(p,1);
        check(![p hasEdits] && p.editing,@"reset draft");
        [p leaveConfig:nil];check(!p.editing,@"cancel edit");[p leaveConfig:nil];waitUI();
        check(!p.config && p.window.contentView==p.home,@"return overview");
        [p showConfig:nil];[p editOrSave:nil];[p.frequencies[0] selectItemAtIndex:3];[p leaveConfig:nil];clickSheet(p,1);
        check(!p.editing && [p.baseline isEqual:initialRules],@"discard");
        [p.addGroupButton performClick:nil]; waitUI();
        check(p.sheet.accessoryView!=nil,@"creation form missing");
        NSPopUpButton *strategy=(NSPopUpButton *)[p.sheet.accessoryView viewWithTag:103];
        check([strategy.titleOfSelectedItem isEqual:@"任意 Wi-Fi"],@"new group defaults to any Wi-Fi");
        [strategy selectItemWithTitle:@"指定 Wi-Fi"];
        [(NSTextField *)[p.sheet.accessoryView viewWithTag:101] setStringValue:@"指定测试"];
        [p.sheet.buttons[0] performClick:nil];waitUI();waitUI();
        wifi=(WiFiPicker *)p.sheet.accessoryView;
        check([wifi isKindOfClass:WiFiPicker.class] && !wifi.selection.count && !p.sheet.buttons[1].enabled && wifi.applyAll.hidden,@"choose explicitly");
        [wifi.boxes[home] performClick:nil];
        check(p.sheet.buttons[1].enabled,@"single named network allowed");
        clickSheet(p,0);
        check(!p.editing && p.groups.count==4,@"cancel creation");
        [p.addGroupButton performClick:nil];waitUI();
        [(NSTextField *)[p.sheet.accessoryView viewWithTag:101] setStringValue:@"设计工具"];
        GroupIconPicker *picker = (GroupIconPicker *)[p.sheet.accessoryView viewWithTag:102];
        check([[p.sheet.accessoryView viewWithTag:103] isKindOfClass:NSPopUpButton.class] &&
              [[p.sheet.accessoryView viewWithTag:104] isKindOfClass:NSButton.class], @"icon controls must not shadow network or enable controls");
        check(picker.category.numberOfItems == 10 && picker.grid.subviews.count == 204, @"all categories");
        check([picker.accessibilityRole isEqual:NSAccessibilityGroupRole] &&
              [picker.accessibilityChildren containsObject:picker.search] &&
              [picker.accessibilityChildren containsObject:picker.category], @"icon picker exposes search and categories");
        [picker.category selectItemWithTitle:@"网络连接"];
        [picker filterIcons:nil];
        check(picker.grid.subviews.count == 24, @"network category");
        picker.search.stringValue = @"Wi-Fi";
        [picker filterIcons:nil];
        check(picker.grid.subviews.count == 1, @"English icon search");
        [(NSButton *)picker.grid.subviews.firstObject performClick:nil];
        check([picker.selectedIcon isEqual:@"lucide.wifi"], @"selected network icon");
        picker.search.stringValue = @"无此图标";
        [picker filterIcons:nil];
        check(!picker.emptyLabel.hidden && [picker.selectedIcon isEqual:@"lucide.wifi"], @"empty search preserves selection");
        [picker.category selectItemAtIndex:0];
        picker.search.stringValue = @"公文包";
        [picker filterIcons:nil];
        [(NSButton *)picker.grid.subviews.firstObject performClick:nil];
        check([picker.selectedIcon isEqual:@"briefcase"], @"legacy symbol selection");
        picker.search.stringValue = @"";
        [picker filterIcons:nil];
        waitUI();
        save(p.sheet.window.contentView.superview,@"create-group");
        clickSheet(p,1);
        check(p.groups.count==5 && p.activeGroup==4 && p.editing && [p hasEdits],@"add group");
        check([p.groups[4][@"wifiScope"] isEqual:anyScope()],@"explicit wildcard in draft");
        NSString *uuid=p.groups[4][@"id"];
        NSTextView *custom=p.pages[4].documentView;
        custom.string=@"https://Office.Example.com/docs\nbat.bing.com";
        [p selectGroup:nil];
        check([p.navRows[6][@"label"] isEqual:@"设计工具(2)"],@"custom count");
        check(nameIssue(@"设计工具",p.groups,@"different") && nameIssue(@"默认网络",p.groups,uuid) && nameIssue(@"",p.groups,uuid),@"name validation");
        [p.editGroupButton performClick:nil]; waitUI();
        picker = (GroupIconPicker *)[p.sheet.accessoryView viewWithTag:102];
        check([picker.selectedIcon isEqual:@"briefcase"], @"edit keeps existing symbol");
        picker.search.stringValue = @"调色板";
        [picker filterIcons:nil];
        check(picker.grid.subviews.count == 1, @"Chinese icon search");
        [(NSButton *)picker.grid.subviews.firstObject performClick:nil];
        [picker.category selectItemWithTitle:@"设计影音"];
        picker.search.stringValue = @"";
        [picker filterIcons:nil];
        waitUI();
        save(p.sheet.window.contentView.superview,@"design-icons");
        [(NSTextField *)[p.sheet.accessoryView viewWithTag:101] setStringValue:@"设计协作"];
        clickSheet(p,1);
        check([p.groups[4][@"name"] isEqual:@"设计协作"] && [p.groups[4][@"id"] isEqual:uuid] && [p.groups[4][@"icon"] isEqual:@"lucide.palette"],@"edit metadata");
        [p.addGroupButton performClick:nil];waitUI();
        [(NSTextField *)[p.sheet.accessoryView viewWithTag:101] setStringValue:@"云服务"];
        [(NSPopUpButton *)[p.sheet.accessoryView viewWithTag:103] selectItemAtIndex:1];
        clickSheet(p,1);
        check([p.groups[5][@"network"] isEqual:@"default"] && p.activeGroup==5,@"default policy");
        [(NSTextView *)p.pages[5].documentView setString:@"cloud.example.cn"];
        [p selectGroup:nil];
        check(![p tableView:p.sidebar pasteboardWriterForRow:0] && [p tableView:p.sidebar pasteboardWriterForRow:6],@"drag sources");
        GroupDrag *drag=[GroupDrag new];
        drag.draggingSource=p.sidebar;
        drag.draggingPasteboard=[NSPasteboard pasteboardWithUniqueName];
        [drag.draggingPasteboard writeObjects:@[[p tableView:p.sidebar pasteboardWriterForRow:6]]];
        check(![p tableView:p.sidebar validateDrop:(id)drag proposedRow:3 proposedDropOperation:NSTableViewDropAbove],@"reject drops on system groups");
        check([p tableView:p.sidebar acceptDrop:(id)drag row:8 dropOperation:NSTableViewDropAbove],@"move to last");
        [drag.draggingPasteboard releaseGlobally];
        check(p.pages[5].documentView==custom && [p.groups[5][@"id"] isEqual:uuid] && [custom.string containsString:@"Office"],@"sort follows draft");
        [p toggleGroup:nil]; check(![p.groups[5][@"enabled"] boolValue],@"toggle off");
        [p toggleGroup:nil]; check([p.groups[5][@"enabled"] boolValue],@"toggle on");
        p.search.stringValue=@"office.example";[p searchAction:nil];
        check(p.activeGroup==5 && p.navRows.count==2 && ![p tableView:p.sidebar pasteboardWriterForRow:0],@"custom search");
        p.search.stringValue=@"";p.activeGroup=3;[p selectGroup:nil];[p toggleGroup:nil];
        check([p.explanation.stringValue containsString:@"Google"] && p.deleteGroupButton.hidden,@"system protections");
        p.activeGroup=5;[p selectGroup:nil];waitUI();save(p.config,@"groups");
        [p editOrSave:nil];waitUI();
        check([checkedRules(p.pending)[@"groups"] isEqual:p.groups],@"metadata round trip");
        clickSheet(p,0);
        p.activeGroup=3;[p selectGroup:nil];[p toggleGroup:nil];
        p.activeGroup=5;[p selectGroup:nil];[p editOrSave:nil];waitUI();
        NSTextView *groupDiff=[(NSScrollView *)p.sheet.accessoryView documentView];
        check([groupDiff.string containsString:@"默认网络"] && [groupDiff.string containsString:@"两种策略重复"] && [groupDiff.string containsString:@"bat.bing.com"],@"default takes precedence");
        NSString *snapshot=[p.pending copy];
        save(p.sheet.window.contentView.superview,@"group-diff");
        clickSheet(p,1);
        check([p.intent isEqual:snapshot],@"simulated grouped save");
        p.baseline=snapshot;
        [p displayRules:checkedRules(snapshot) editing:NO];
        check([p.groups[5][@"id"] isEqual:uuid] && ![p hasEdits] && [custom.string isEqual:@"office.example.com\nbat.bing.com"],@"reopen");
        [p editOrSave:nil];
        [p.editGroupButton performClick:nil];
        waitUI();
        picker = (GroupIconPicker *)[p.sheet.accessoryView viewWithTag:102];
        check([picker.selectedIcon isEqual:@"lucide.palette"] && [picker.caption.stringValue isEqual:@"调色板"], @"reopen saved Lucide icon");
        check(NSIntersectsRect(picker.grid.visibleRect, [picker.grid.subviews[[groupIcons() indexOfObject:picker.selectedIcon]] frame]), @"scroll current icon into view");
        clickSheet(p,0);
        [p.deleteGroupButton performClick:nil];clickSheet(p,0);check(p.groups.count==6 && ![p hasEdits],@"cancel deletion");
        [p.deleteGroupButton performClick:nil];clickSheet(p,1);check(p.groups.count==5 && [p hasEdits],@"confirm deletion");
        [p leaveConfig:nil];clickSheet(p,1);
        check(p.groups.count==6 && [p.groups[5][@"id"] isEqual:uuid],@"discard restores group");
        p.activeGroup=6;[p selectGroup:nil];check(!p.networkPane.hidden && p.groupSwitch.hidden,@"dynamic settings index");
        [p toggleGroup:nil];[p deleteGroup:nil];check(!p.window.attachedSheet,@"ignore settings management");
        NSLog(@"PASS create, rename, icon, policy, reorder, toggle, conflict preview, reload, delete, restore");
        [p leaveConfig:nil]; [p.window orderOut:nil];
        NSLog(@"PASS view, edit, validations, URL conversion, frequency, preview, cancel, accept mock save, restore, navigation");
    }
    return 0;
}
