// A cancelled first run leaves the overview usable and the install action visible.
- (void)renderSetup {
    if(!needsSetup())return;
    self.heading.stringValue=L(@"首次设置");
    self.subtitle.stringValue=L(@"安装后台后可设置分流和共享盘。默认网络可单独切换。");
    self.configButton.title=L(@"开始设置…");
    self.configButton.toolTip=L(@"为当前账户安装后台任务");
    self.migrationButton.hidden=YES;
    self.refreshLabel.hidden=NO;
    self.identityButton.hidden=YES;
    for(NSSwitch *control in self.rowSwitches)control.enabled=NO;
    self.shareSettings.enabled=self.shareMenu.enabled=NO;
    for(NSTextField *value in self.values)value.stringValue=L(@"未设置");
    self.footnote.stringValue=L(@"安装需要管理员授权，不会自动开启分流或连接共享盘。");
}
#if !NETSWITCH_PROFILE_BUILD
- (void)populateSetupScope:(NSPopUpButton *)devices {
    NSPopUpButton *scope=(NSPopUpButton *)[devices.superview viewWithTag:302];
    [scope removeAllItems];
    [scope addItemWithTitle:L(@"任意 Wi-Fi")];
    NSDictionary *known=knownNetworksForDevice(devices.selectedItem.representedObject);
    for(NSString *key in alphabeticalWiFi(known)){
        NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:known[key] action:nil keyEquivalent:@""];
        item.representedObject=@{key:known[key]};
        [scope.menu addItem:item];
    }
    [scope selectItemAtIndex:0];
}
- (void)installForDevice:(NSString *)device scope:(NSDictionary *)scope {
    if(self.busy || !needsSetup())return;
    if(![device isEqual:@"none"] && ![wirelessDevices() containsObject:device]){
        [self message:L(@"网络接口已变化") detail:L(@"请刷新后重试。")];return;
    }
    NSMutableDictionary *model=[checkedRules(portableRules) mutableCopy];
    NSMutableArray *groups=[model[@"groups"] mutableCopy];
    for(NSUInteger i=0;i<3;i++)groups[i]=groupWithScope(groups[i],scope?:anyScope());
    model[@"groups"]=groups;
    NSInteger index=0;NSString *issue=nil;
    NSString *rules=encodeRules(model,NO,&issue,&index);
    if(!rules || !configureAccount(getuid(),loginHome(),device,rules)){
        [self message:L(@"无法核对配置") detail:issue?:L(@"请刷新后重试。")];return;
    }
    self.busy=YES;
    NSString *error=[self authorizeHome:@"install"];
    self.busy=NO;
    if(error!=nil){
        if(error.length){
            BOOL legacy=[error containsString:@"legacy"] || [error containsString:@"conflict"];
            [self message:L(@"未完成安装") detail:legacy?L(@"检测到已有的后台服务。请先使用原版管理已有配置，避免两个版本同时分流。"):
                L(@"请检查管理员授权、当前登录账户和已有任务文件。安装器不会覆盖已有文件。")];
        }
        return;
    }
    BOOL verified=!needsSetup() && [sha(readText(routeTool)) isEqual:networkV4] && [mountRevision() isEqual:mountCurrent] &&
        [readText(ruleFile) isEqual:rules] && [readText(shareFile) isEqual:@"shares1\n"] && [installedChecks() isEqual:defaultChecks()] &&
        [readText(jobPaths[0]) isEqual:routeJobXML] && [readText(jobPaths[1]) isEqual:agentJobXML] && rememberReader();
    [self buildHome];
    [self refresh:nil];
    if(!verified || !both(self.state,@"off")){
        [self message:L(@"安装后未能核对") detail:L(@"请刷新并检查共享盘配置和后台状态。")];return;
    }
    [self message:L(@"已完成设置") detail:L(@"请先核对分组和 Wi-Fi 范围，再开启自动分流。要使用共享盘，请选择网络并点击「添加」。")];
}
#endif
- (void)showSetup:(id)sender {
#if !NETSWITCH_PROFILE_BUILD
    if(!needsSetup() || self.busy || self.window.attachedSheet || self.config || self.hostsPage)return;
    NSArray *interfaces=wirelessDevices();
    NSString *details=L(@"为当前账户安装系统路由任务和登录时使用的挂载任务。两项默认关闭，不改变默认网络。可稍后在概览完成设置。");
    if(!interfaces.count)details=[details stringByAppendingString:L(@" 未检测到 Wi-Fi 接口，目前只能使用有线共享盘和默认网络切换。")];
    NSAlert *alert=[self confirmation:L(@"设置 NetSwitch") body:details];
    NSView *form=[[NSView alloc] initWithFrame:NSMakeRect(0,0,402,119)];
#ifdef NETSWITCH_TEST_FIXTURE
    NSString *login=@"Demo"; NSNumber *number=@725;
#else
    NSString *login=NSUserName(); NSNumber *number=@(getuid());
#endif
    textField(form,NSMakeRect(0,96,402,20),[NSString stringWithFormat:L(@"当前账户  %@  ·  UID %@"),login,number],13,NSFontWeightSemibold,NSColor.labelColor);
    textField(form,NSMakeRect(0,63,166,21),L(@"Wi-Fi 接口"),13,NSFontWeightRegular,NSColor.labelColor);
    textField(form,NSMakeRect(0,27,166,21),L(@"初始分组范围"),13,NSFontWeightRegular,NSColor.labelColor);
    NSPopUpButton *devices=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(164,58,238,30) pullsDown:NO];
    NSPopUpButton *scope=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(164,22,238,30) pullsDown:NO];
    [devices setAccessibilityLabel:L(@"Wi-Fi 接口")];[scope setAccessibilityLabel:L(@"初始分组范围")];
    [form addSubview:devices];[form addSubview:scope];scope.tag=302;
    for(NSString *name in interfaces.count?interfaces:@[@"none"]){
        [devices addItemWithTitle:[name isEqual:@"none"]?L(@"未检测到"):name];
        devices.lastItem.representedObject=name;
    }
    devices.enabled=interfaces.count>1;
    devices.target=self;devices.action=@selector(populateSetupScope:);
    [self populateSetupScope:devices];scope.enabled=interfaces.count>0;
    textField(form,NSMakeRect(0,0,402,19),L(@"分组范围可在安装后单独修改。"),12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    alert.accessoryView=form;
    __weak SwitchPanel *weak=self;
    [self confirmConfig:alert button:L(@"授权并安装…") action:^{
        [weak installForDevice:devices.selectedItem.representedObject scope:scope.selectedItem.representedObject];
    }];
#endif
}
