static NSString *const shareNetworkPreference = @"NetSwitchSelectedShareNetwork";

- (void)reloadShareNetworks {
    self.shareChecks=installedChecks();
    self.shareRaw=readText(shareFile);
    BOOL hasFile=[NSFileManager.defaultManager fileExistsAtPath:shareFile];
    self.knownNetworks=knownWiFi();
    self.bindings=hasFile?decodeShares(self.shareRaw):accountMode?@{}:(self.shareChecks?initialLegacyBindings(self.knownNetworks,[self.state[1] isEqual:@"on"],self.shareChecks[1]):nil);
    NSString *routeHash=sha(readText(routeTool)), *agentHash=mountRevision();
    self.needsBackendUpdate=hasFile && self.bindings &&
        ([routeHash isEqual:networkV46] || [routeHash isEqual:networkV47] ||
         [agentHash isEqual:mountV46] || [agentHash isEqual:mountV50]);
    self.needsMigration=self.needsBackendUpdate || (!hasFile && self.bindings.count>0);
    self.migrationButton.title=self.needsBackendUpdate?L(@"更新后台…"):L(@"导入共享盘绑定…");
    NSMutableDictionary *names=[self.knownNetworks mutableCopy],*devices=[NSMutableDictionary dictionary];
    for(NSString *key in names)devices[key]=wifiDevice;
    for(NSDictionary *p in self.bindings.allValues) {
        if(!names[p[@"key"]])names[p[@"key"]]=p[@"name"];
        devices[p[@"key"]]=p[@"dev"];
    }
    NSString *profile=wifiProfileToken();
    NSString *current=activeSSIDKey();
    if(current)rememberNetwork(profile,current);
    self.identityButton.hidden=current.length>0;
    NSMutableDictionary *online=[NSMutableDictionary dictionary];
    NSMutableArray *args=[NSMutableArray arrayWithObject:@"list"];
    for(NSDictionary *n in self.networks[@"online"])if([n[@"device"] hasPrefix:@"en"])[args addObject:n[@"device"]];
    NSString *probe=shareRun(args,NULL);
    for(NSString *line in [probe componentsSeparatedByString:@"\n"]){
        NSArray *a=[line componentsSeparatedByString:@" "];
        if(a.count!=3 || !wifiKeyOK(a[1]))continue;
        NSString *key=a[1],*dev=a[0];
        if(devices[key] && ![devices[key] isEqual:dev])continue;
        if([dev isEqual:wifiDevice]){
            if(current && names[current])key=current;
            else if(!self.bindings[key])continue;
        }
        online[key]=a[2];devices[key]=dev;
        if(!names[key]){
            NSString *name=networkName(dev);
            for(NSDictionary *n in self.networks[@"online"])if([n[@"device"] isEqual:dev])name=n[@"name"];
            names[key]=[NSString stringWithFormat:@"%@ %@",[name substringToIndex:MIN(name.length,(NSUInteger)15)],[key substringToIndex:6].uppercaseString];
        }
    }
    self.shareNames=names; self.devices=devices; self.onlineKeys=online;
    [self rebuildShareMenu];
}
- (void)rebuildShareMenu {
    NSDictionary *names=self.shareNames, *online=self.onlineKeys;
    [self.shareMenu removeAllItems];
    NSString *preferred=[NSUserDefaults.standardUserDefaults stringForKey:shareNetworkPreference];
    if(preferred && names[preferred]){
        self.shareKey=preferred;
    } else if(!names[self.shareKey?:@""]){
        self.shareKey=!accountMode && names[ssidKey(@"Demo-Office")]?ssidKey(@"Demo-Office"):(orderedWifiKeys(self.bindings).firstObject?:alphabeticalWiFi(names).firstObject);
        for(NSString *k in orderedWifiKeys(self.bindings))if(online[k]){self.shareKey=k;break;}
    }
    NSMutableArray *keys=[NSMutableArray array];
    for(NSString *name in legacySSIDs())if(self.bindings[ssidKey(name)])[keys addObject:ssidKey(name)];
    for(NSString *k in alphabeticalWiFi(names))if(self.bindings[k] && ![keys containsObject:k])[keys addObject:k];
    for(NSString *k in alphabeticalWiFi(names))if(online[k] && ![keys containsObject:k])[keys addObject:k];
    NSInteger divider=keys.count;
    for(NSString *k in alphabeticalWiFi(names))if(![keys containsObject:k])[keys addObject:k];
    NSInteger index=0;
    for(NSString *key in keys){
        if(index++==divider && divider)[self.shareMenu.menu addItem:NSMenuItem.separatorItem];
        NSString *text=[NSString stringWithFormat:@"%@  ·  %@",names[key],online[key]?L(@"在线"):(self.bindings[key]?L(@"已配置"):L(@"已知网络"))];
        NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:text action:nil keyEquivalent:@""];
        item.representedObject=key;
        item.toolTip=[NSString stringWithFormat:@"%@ · %@ · %@",self.devices[key],online[key]?:L(@"未连接"),[key substringToIndex:8]];
        [self.shareMenu.menu addItem:item];
        if([key isEqual:self.shareKey])[self.shareMenu selectItem:item];
    }
}
- (void)renderShare:(id)sender {
    if(sender && sender==self.shareMenu){
        NSString *selected=self.shareMenu.selectedItem.representedObject;
        if(selected && self.shareNames[selected]){
            self.shareKey=selected;
            [NSUserDefaults.standardUserDefaults setObject:selected forKey:shareNetworkPreference];
        }
    }
    NSString *key=self.shareKey?:@"";
    NSDictionary *p=self.bindings[key];
    BOOL connected=self.onlineKeys[key]!=nil;
    self.shareMenu.toolTip=self.shareMenu.selectedItem.toolTip?:L(@"选择共享盘所属网络");
    BOOL ok=self.state && self.bindings && self.shareChecks && !self.busy && [@[@"on",@"off"] containsObject:self.state[1]];
    BOOL mounted=NO,known=YES;
    NSString *answer=nil;
    if(p){
#ifdef NETSWITCH_TEST_FIXTURE
        mounted=[self.state[2] isEqual:@"yes"];
#else
        answer=shareRun(shareArgs(@"status",p),NULL);
        known=answer!=nil;mounted=[answer isEqual:@"yes"];
#endif
    }
    self.shareMenu.enabled=!self.busy;
    self.shareSettings.enabled=ok && self.shareKey && !self.needsMigration;
    self.shareMenu.enabled=self.shareMenu.numberOfItems>0 && !self.busy;
    self.shareSettings.title=p?L(@"设置…"):L(@"添加…");
    self.shareLabel.stringValue=p?[NSString stringWithFormat:L(@"%@ 共享盘"),p[@"volume"]]:L(@"共享盘");
    self.shareLabel.toolTip=p?smbAddress(p):L(@"按所选网络添加共享盘");
    self.rowSwitches[1].enabled=ok && p && !self.needsMigration;
    self.rowSwitches[1].state=[p[@"auto"] boolValue];
    BOOL connecting=[answer isEqual:@"connecting"];
    self.rowSwitches[2].enabled=ok && p && !self.needsMigration && known && !connecting && (mounted || connected);
    self.shareMounted=mounted;
    self.rowSwitches[2].state=mounted;
    [self.rowSwitches[2] setAccessibilityLabel:self.shareLabel.stringValue];
    self.values[1].stringValue=!ok?L(@"无法读取"):!p?L(@"未配置"):[p[@"auto"] boolValue]?L(@"已开启"):L(@"已停用");
    self.values[2].stringValue=!ok || !known?L(@"无法读取"):!p?L(@"未配置"):mounted?L(@"已挂载"):connected?L(@"未连接"):L(@"网络离线");
    if (ok && connected && !mounted && (connecting || [p[@"auto"] boolValue])) {
        NSDictionary *states=@{@"connecting":L(@"连接中"), @"auth":L(@"需要登录"),
            @"failed":L(@"连接失败"), @"paused":L(@"已暂停"), @"cancelled":L(@"已暂停"),
            @"settling":L(@"等待网络")};
        if (answer && states[answer]) self.values[2].stringValue=states[answer];
    }
    for(int i=1;i<=2;i++)self.values[i].textColor=self.rowSwitches[i].state?NSColor.systemGreenColor:NSColor.secondaryLabelColor;
    self.footnote.stringValue=self.needsBackendUpdate?L(@"请更新后台以启用静默挂载和重复连接保护。"):self.needsMigration?[NSString stringWithFormat:L(@"待保存  ·  %@ 和 %@ 将沿用原共享盘设置。"),legacySSIDs()[0],legacySSIDs()[1]]:!ok?L(@"请刷新并检查共享盘配置和后台状态。"):p?[NSString stringWithFormat:@"%@  ·  %@",smbAddress(p),[p[@"auto"] boolValue]?[NSString stringWithFormat:L(@"每 %@ 秒检查"),p[@"period"]]:L(@"仅手动连接")]:L(@"所选网络未设置共享盘，点击「添加」进行配置。");
}
- (void)editShare:(id)sender {
    if(!self.shareSettings.enabled || self.window.attachedSheet || self.busy)return;
    NSString *key=self.shareKey;
    NSDictionary *old=self.bindings[key];
    NSAlert *a=[self confirmation:[NSString stringWithFormat:L(@"「%@」的共享盘"),self.shareNames[key]]
        body:L(@"只在这个网络上连接。填写内网 IPv4 和共享名，登录凭据由访达管理。取消勾选「使用共享盘」可移除绑定。")];
    NSView *v=[[NSView alloc] initWithFrame:NSMakeRect(0,0,432,208)];
    NSButton *use=[NSButton checkboxWithTitle:L(@"在这个网络上使用共享盘") target:nil action:nil];
    use.frame=NSMakeRect(0,178,400,24);use.state=YES;use.tag=201;[v addSubview:use];
    NSArray *names=@[L(@"网络备注"),L(@"共享盘地址"),L(@"检查间隔（秒）")];
    NSArray *values=@[self.shareNames[key],old?smbAddress(old):@"",[old[@"period"] stringValue]?:@"20"];
    NSMutableArray<NSTextField *> *fields=[NSMutableArray array];
    for(int i=0;i<3;i++){
        CGFloat y=141-40*i;
        textField(v,NSMakeRect(3,y+1,113,22),names[i],13,NSFontWeightMedium,NSColor.secondaryLabelColor);
        NSTextField *f=[[NSTextField alloc] initWithFrame:NSMakeRect(115,y,310,26)];
        f.usesSingleLineMode=YES;f.stringValue=values[i];f.tag=202+i;
        f.placeholderString=i==1?@"smb://192.168.1.10/files":i==2?L(@"5 至 3600 秒"):L(@"例如「家里」");
        [f setAccessibilityLabel:names[i]];[v addSubview:f];[fields addObject:f];
    }
    fields[0].enabled=!self.knownNetworks[key];
    NSButton *automatic=[NSButton checkboxWithTitle:L(@"连接这个网络时自动挂载") target:nil action:nil];
    automatic.state=[old[@"auto"] boolValue];automatic.frame=NSMakeRect(0,28,420,24);automatic.tag=205;[v addSubview:automatic];
    textField(v,NSMakeRect(3,1,427,21),L(@"共享名支持英文字母、数字、下划线、点和连字符。"),12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    a.accessoryView=v;
    __weak SwitchPanel *weak=self;
    [self confirmConfig:a button:L(@"预览更改…") action:^{
        SwitchPanel *panel=weak;
        if(!use.state){if(old)[panel previewShare:nil];return;}
        NSString *url=fields[1].stringValue;
        NSArray *parts=[url componentsSeparatedByString:@"/"];
        NSNumber *seconds=checkSeconds(fields[2].stringValue);
        if((!wifiLabelOK(fields[0].stringValue) && ![ssidKey(fields[0].stringValue) isEqual:key]) || ![url hasPrefix:@"smb://"] || parts.count!=4 ||
            !validSMB(parts[2],parts[3]) || !seconds){
            [panel message:L(@"请检查共享盘配置") detail:L(@"备注限 1 到 32 字。地址示例为 smb://192.168.1.10/files，检查间隔为 5 到 3600 整数秒。")];return;
        }
        [panel previewShare:@{@"key":key,@"dev":panel.devices[key],@"name":fields[0].stringValue,@"auto":@(automatic.state==NSControlStateValueOn),@"period":seconds,@"ip":parts[2],@"volume":parts[3]}];
    }];
}
- (void)previewShare:(NSDictionary *)p {
    NSString *key=self.shareKey;
    NSDictionary *old=self.bindings[key];
    for(NSString *other in self.shareNames)if(p && ![other isEqual:key] && [p[@"name"] isEqual:self.shareNames[other]]){
        [self message:L(@"网络备注重复") detail:L(@"请为不同网络设置不同备注，方便区分共享盘。")];return;
    }
    if([p isEqual:old] && self.shareRaw){[self message:L(@"没有实际更改") detail:L(@"已保留原设置。")];return;}
    if(self.rowSwitches[2].state && (!p || ![smbAddress(p) isEqual:smbAddress(old)])){
        [self message:L(@"请先弹出共享盘") detail:L(@"为避免中断使用中的文件，先在原网络下正常弹出，再修改地址或移除绑定。")];return;
    }
    NSMutableDictionary *bindings=[self.bindings mutableCopy];
    if(p)bindings[key]=p;else [bindings removeObjectForKey:key];
    NSString *next=encodeShares(bindings);
    if(!next){[self message:L(@"未能保存共享盘") detail:L(@"请检查地址、网络名称及绑定数量（最多 32 个）。")];return;}
    NSString *body=p?[NSString stringWithFormat:L(@"%@\n%@  ·  每 %@ 秒检查\n%@"),smbAddress(p),[p[@"auto"] boolValue]?L(@"自动挂载已选"):L(@"仅手动连接"),p[@"period"],[p[@"auto"] boolValue]?L(@"后台静默连接。需要登录时，请手动打开共享盘开关。"):L(@"不会自动连接，已挂载的共享盘保留。")]:L(@"将停止维护这个网络的共享盘路径。不会删除服务器上的文件。");
    body=[body stringByAppendingString:L(@"\n\n需要管理员授权。保存将更新并重载后台任务，分流开关和其他网络的绑定保持不变。")];
    NSAlert *a=[self confirmation:[NSString stringWithFormat:L(@"%@「%@」的共享盘设置？"),p?L(@"保存"):L(@"移除"),p?p[@"name"]:self.shareNames[key]] body:body];
    __weak SwitchPanel *weak=self;
    [self confirmConfig:a button:L(@"确认保存…") action:^{[weak persistShares:next];}];
}
- (void)persistShares:(NSString *)next {
    BOOL upgrading=[self.shareRaw isEqual:next];
    NSNumber *expectedTick=shareTick(decodeShares(next),self.shareChecks[1]);
    BOOL expectAuto=NO;
    for(NSDictionary *p in decodeShares(next).allValues)if([p[@"auto"] boolValue])expectAuto=YES;
    NSString *source=shareSaveScript(self.shareRaw,next,self.state[1],self.shareChecks);
    if(!source){[self message:L(@"无法核对配置") detail:L(@"请刷新后重试。")];return;}
    self.busy=YES;
    NSDictionary *error=nil;
    NSAppleEventDescriptor *result=[[[NSAppleScript alloc] initWithSource:source] executeAndReturnError:&error];
    self.busy=NO;
    [self refresh:nil];
    if(!result){
        if([error[NSAppleScriptErrorNumber] integerValue]!=-128)[self message:L(@"保存失败") detail:helperMessage(error[NSAppleScriptErrorMessage])?:L(@"请核对后台任务。")];
    } else if(![self.shareRaw isEqual:next] || ![sha(readText(routeTool)) isEqual:networkV4] || ![mountRevision() isEqual:mountCurrent] || ![self.shareChecks[1] isEqual:expectedTick] || ![self.state[1] isEqual:expectAuto?@"on":@"off"]){
        [self message:L(@"保存后未能核对") detail:L(@"请刷新并检查实际配置。")];
    } else self.footnote.stringValue=upgrading?L(@"已更新分流和挂载后台，原有设置已保留。"):L(@"已保存并核对所选网络的共享盘配置。");
}

- (void)authorizeWiFi:(id)sender {
    if(self.busy || self.window.attachedSheet)return;
    NSAlert *a=[self confirmation:L(@"允许识别当前 Wi-Fi？") body:L(@"macOS 可能需要定位授权才能提供当前 Wi-Fi 名称。NetSwitch 只用它匹配分流和共享盘，不请求坐标。拒绝后仍可浏览已知网络，无法确认名称时不会按名称连接共享盘。授权后请点刷新。")];
    __weak SwitchPanel *weak=self;
    [self confirmConfig:a button:L(@"继续…") action:^{
        SwitchPanel *panel=weak;
        panel.location=[CLLocationManager new];
        if(panel.location.authorizationStatus==kCLAuthorizationStatusNotDetermined)[panel.location requestWhenInUseAuthorization];
        else if(panel.location.authorizationStatus==kCLAuthorizationStatusDenied || panel.location.authorizationStatus==kCLAuthorizationStatusRestricted)
            [panel message:L(@"未取得定位授权") detail:L(@"请在系统设置的「隐私与安全性 → 定位服务」中允许网络分流开关，再点刷新。")];
        else [panel refresh:nil];
    }];
}
- (void)confirmMigration:(id)sender {
    if(needsSetup()){[self showSetup:sender];return;}
    if(!self.needsMigration || self.busy || self.window.attachedSheet)return;
    if(self.needsBackendUpdate){
        NSAlert *alert=[self confirmation:L(@"更新分流和挂载后台？") body:L(@"更新后台并启用静默挂载。保留分组、共享盘绑定和检查间隔。需要管理员授权。")];
        NSString *next=self.shareRaw;
        __weak SwitchPanel *weak=self;
        [self confirmConfig:alert button:L(@"确认更新…") action:^{[weak persistShares:next];}];
        return;
    }
    NSDictionary *p=self.bindings[ssidKey(@"Demo-Office")];
    NSString *next=encodeShares(self.bindings);
    NSString *body=[NSString stringWithFormat:L(@"%@ 和 %@ 将分别绑定 %@。自动挂载保持%@，检查间隔为 %@ 秒。\n\n保存会写入两个网络的绑定并更新后台任务。不会切换 Wi-Fi、修改分组或强制弹出共享盘。需要管理员授权。"),legacySSIDs()[0],legacySSIDs()[1],smbAddress(p),[p[@"auto"] boolValue]?L(@"开启"):L(@"关闭"),p[@"period"]];
    NSAlert *a=[self confirmation:L(@"保存两个已知 Wi-Fi 的共享盘绑定？") body:body];
    __weak SwitchPanel *weak=self;
    [self confirmConfig:a button:L(@"确认保存…") action:^{[weak persistShares:next];}];
}
