// Reuse the panel fixture, but inspect sheets without ever accepting a change.
@interface LanguagePreview : Preview
@end
@implementation LanguagePreview
- (void)present:(NSAlert *)alert choices:(NSArray *)actions { self.sheet=alert; }
- (void)refresh:(id)sender {
    if (self.config || self.hostsPage) return;
    self.networks=@{@"online":@[@{@"device":@"en21",@"name":@"iPad USB"}]};
    self.shareChecks=defaultChecks();
    self.shareKey=ssidKey(@"Demo-Office");
    self.shareNames=knownWiFi();
    self.bindings=initialLegacyBindings(self.shareNames,YES,@20);
    self.onlineKeys=@{self.shareKey:@"192.168.8.1"};
    [self.shareMenu removeAllItems];
    [self.shareMenu addItemWithTitle:[NSString stringWithFormat:@"%@  ·  %@",self.shareNames[self.shareKey],L(@"在线")]];
    [self render:@[@"on",@"on",@"yes",@"yes",@"en21"]];
    self.refreshLabel.stringValue=[NSString stringWithFormat:L(@"上次刷新 %@  ·  %lu 个可选网络"),@"12:30:00",1UL];
}
@end

static int layoutIssues;
static void checkWidths(NSView *view) {
    if (view.hidden) return;
    if ([view isKindOfClass:NSButton.class] || [view isKindOfClass:NSTextField.class]) {
        NSControl *c=(NSControl *)view;
        BOOL button=[c isKindOfClass:NSButton.class];
        NSString *text=button?[(NSButton *)c title]:c.stringValue;
        if (!text.length || (!button && [(NSTextField *)c isEditable]) || [text containsString:@"\n"]) return;
        CGFloat needed=button?c.intrinsicContentSize.width:ceil([text sizeWithAttributes:@{NSFontAttributeName:c.font}].width)+2;
        if (needed>NSWidth(c.frame)+1) {
            NSLog(@"CLIP %@ %@ needs %.0f, has %.0f",languageChoice,text,needed,NSWidth(c.frame));
            layoutIssues++;
        }
        return;
    }
    if ([view isKindOfClass:NSScrollView.class]) return;
    for(NSView *child in view.subviews) checkWidths(child);
}

static void checkLanguages(void) {
    check([preferredLanguage(@[@"de-DE",@"zh-TW"]) isEqual:@"zh-Hant"] &&
          [preferredLanguage(@[@"zh-Hant-HK"]) isEqual:@"zh-Hant"] &&
          [preferredLanguage(@[@"zh-Hans-HK"]) isEqual:@"zh-Hans"] &&
          [preferredLanguage(@[@"en-GB"]) isEqual:@"en"] &&
          [preferredLanguage(@[@"fr"]) isEqual:@"zh-Hans"],@"system language resolution");
    LanguagePreview *p=[LanguagePreview new];
    NSUserDefaults *defaults=NSUserDefaults.standardUserDefaults;
    NSString *previous=[defaults stringForKey:languagePreference];
    selectLanguage(@"system");
    [p buildWindow];
    [NSApp activateIgnoringOtherApps:YES];
    [p.window makeKeyAndOrderFront:nil];
    NSString *raw=nil;
    for (NSInteger i=1;i<=3;i++) {
        [p.languageMenu selectItemAtIndex:i];
        [p changeLanguage:p.languageMenu];
        waitUI();
        check([[defaults stringForKey:languagePreference] isEqual:languageChoices()[i]],@"language persisted");
        NSString *close=@[@"",@"关闭窗口",@"關閉視窗",@"Close Window"][i];
        check([p.dismissButton.title isEqual:close] && [[NSApp.mainMenu itemAtIndex:0].submenu itemWithTitle:close],@"menu and button");
        checkWidths(p.home);
        check(displayNameIssue(@{@"id":@"custom",@"name":L(@"常用网站")},systemGroups())!=nil,@"localized duplicate");
        check([helperMessage(@"无法读取共享盘绑定。") isEqual:L(@"无法读取共享盘绑定。")],@"helper error");
        check([helperMessage(@"sample diagnostic") isEqual:@"sample diagnostic"],@"unrecognized diagnostic");
        NSDictionary *err=nil;
        check([[[NSAppleScript alloc] initWithSource:authorizationScript(@"routes-on")] compileAndReturnError:&err],@"localized authorization");
        save(p.home,[languageChoice stringByAppendingString:@"-home"]);
        [p editShare:nil];checkWidths(p.sheet.accessoryView);
        save(p.sheet.accessoryView,[languageChoice stringByAppendingString:@"-share"]);
        [p toggleRow:p.rowSwitches[2]];
        check([p.sheet.buttons.firstObject.title isEqual:L(@"取消")] && [p.sheet.messageText isEqual:L(@"弹出这个共享盘？")],@"mounted share action");
        [p showHosts:nil];checkWidths(p.hostsPage);
        save(p.hostsPage,[languageChoice stringByAppendingString:@"-hosts"]);
        [p leaveHosts:nil];
        [p showConfig:nil];
        check(![p hasEdits] && [p.groupTitle.stringValue hasPrefix:@[@"",@"常用网站",@"常用網站",@"Frequent Sites"][i]],@"localized system groups");
        checkWidths(p.config);
        save(p.config,[languageChoice stringByAppendingString:@"-rules"]);
        for (NSUInteger j=0;j<4;j++) {
            p.activeGroup=j;
            [p selectGroup:nil];
            checkWidths(p.explanation);
            [p toggleGroup:nil];
            checkWidths([p.sidebar viewAtColumn:0 row:j makeIfNecessary:YES]);
            [p toggleGroup:nil];
            checkWidths([p.sidebar viewAtColumn:0 row:j makeIfNecessary:YES]);
        }
        p.activeGroup=0;
        [(NSTextView *)p.pages[0].documentView setString:@"192.168.*.*"];
        [p selectGroup:nil];
        check(p.expandBtn.hidden,@"no domain action for LAN rules");checkWidths(p.config);
        [(NSTextView *)p.pages[0].documentView setString:@"*.weixin.qq.com"];
        [p selectGroup:nil];
        check(!p.expandBtn.hidden,@"expand button shown");checkWidths(p.config);
        [p displayRules:checkedRules(initialRules) editing:NO];
        p.activeGroup=0;[p selectGroup:nil];
        [p chooseGroupWiFi:nil];checkWidths(p.sheet.accessoryView);
        WiFiPicker *outlets=(WiFiPicker *)p.sheet.accessoryView;
        [outlets.outlet selectItemAtIndex:2];[outlets validateChoice:nil];checkWidths(outlets);
        [p newGroup:nil];checkWidths(p.sheet.accessoryView);
        save(p.sheet.accessoryView,[languageChoice stringByAppendingString:@"-group"]);
        GroupIconPicker *icons=[p.sheet.accessoryView viewWithTag:102];
        check([icons.caption.stringValue isEqual:L(@"文件夹")],@"localized icon after switching");
        [p addMessagingGroups:nil];checkWidths(p.config);
        save(p.config,[languageChoice stringByAppendingString:@"-presets"]);
        NSString *problem=nil;
        NSInteger index=0;
        NSString *encoded=encodeRules([p draft],NO,&problem,&index);
        check(encoded && checkedRules(encoded) && (!raw || [raw isEqual:encoded]),@"saved names independent of language");
        raw=encoded;
        check([displayGroupName(@{@"id":@"custom",@"name":@"常用网站"}) isEqual:@"常用网站"],@"custom names are literal");
        [p displayRules:checkedRules(initialRules) editing:NO];
        p.activeGroup=p.groups.count;[p selectGroup:nil];checkWidths(p.config);
        save(p.config,[languageChoice stringByAppendingString:@"-network"]);
        check(!p.wifiDNSButton.enabled,@"read-only DNS policy");
        [p.fallbackMenu selectItemAtIndex:1];p.wifiDNSButton.state=NSControlStateValueOn;
        [p selectGroup:nil];checkWidths(p.config);
        [p leaveConfig:nil];
        check(NSEqualSizes(p.home.frame.size,homeSize()),@"return to localized overview");
    }
    [p.window orderOut:nil];
    if(previous)[defaults setObject:previous forKey:languagePreference];
    else [defaults removeObjectForKey:languagePreference];
    selectLanguage(@"zh-Hans");
    check(!layoutIssues,@"localized control widths");
    NSLog(@"PASS language selection, localized controls, menu, names and identical saved rules");
}
