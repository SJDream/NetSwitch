// The UI always shows the last observed state until the requested change is verified.
- (void)toggleRow:(NSSwitch *)sender {
    NSInteger i=sender.tag;
    if(i<0 || i>2 || !self.state || self.busy || self.window.attachedSheet)return;
    NSArray *before=self.state;
    BOOL on=i==0?[before[0] isEqual:@"on"]:i==1?[self.bindings[self.shareKey][@"auto"] boolValue]:self.shareMounted;
    sender.state=on;
    NSString *key=self.shareKey;
    NSDictionary *p=key?self.bindings[key]:nil;
    [self refresh:nil];
    if(![before isEqual:self.state] || (i>0 && (![key isEqual:self.shareKey] || ![p isEqual:self.bindings[key]] || !sender.enabled || sender.state!=on))){
        [self message:L(@"状态已经变化") detail:L(@"已刷新窗口，请核对后重新选择。")];return;
    }
    if(i==1){
        NSMutableDictionary *next=[p mutableCopy];next[@"auto"]=@(!on);
        [self previewShare:next];return;
    }
    if(i==2){
        NSString *body=[NSString stringWithFormat:L(@"网络  %@\n%@\n\n%@"),self.shareNames[key],smbAddress(p),
            on?L(@"请先保存并关闭文件。只尝试正常弹出，遇到占用会停止。本次接入期间暂停自动重连。"):L(@"核对网络和出口后，macOS 可能提示登录。取消后，本次接入期间暂停自动重连。")];
        NSAlert *a=[self confirmation:on?L(@"弹出这个共享盘？"):L(@"连接这个共享盘？") body:body];
        [a addButtonWithTitle:on?L(@"正常弹出"):L(@"连接共享盘")];
        [self present:a choices:@[on?@"eject":@"connect"]];return;
    }
    NSString *detail=on?L(@"网站和应用的新连接将使用默认网络。共享盘配置和已挂载的共享盘保留。"):L(@"后台将按分组的 Wi-Fi 范围更新路由，保留共享盘设置。");
    if(on && ([before[1] isEqual:@"on"] || self.shareRaw))detail=[detail stringByAppendingString:L(@"后台独立维护共享盘路径。")];
    NSAlert *alert=[self confirmation:on?L(@"停用自动分流？"):L(@"开启自动分流？") body:[detail stringByAppendingString:L(@"\n\n需要管理员授权，重启后保留。")]];
    [alert addButtonWithTitle:on?L(@"停用分流"):L(@"开启分流")];
    [self present:alert choices:@[on?@"routes-off":@"routes-on"]];
}
- (void)chooseNetwork:(NSPopUpButton *)sender {
    NSDictionary *target=sender.selectedItem.representedObject;
    [self renderNetworks];
    if(self.busy || self.window.attachedSheet || !target || [target[@"device"] isEqual:self.state[4]])return;
    self.chosenNetwork=target;
    NSString *body=[NSString stringWithFormat:L(@"将「%@」置于当前网络位置的服务顺序首位，其他服务的相对顺序不变。此设置影响整台 Mac，重启后保留。\n\n网络切换可能短暂中断连接。已有分流规则仍然有效，VPN 也可能接管默认路径。需要系统授权。"),target[@"name"]];
    NSAlert *alert=[self confirmation:[NSString stringWithFormat:L(@"优先使用「%@」？"),target[@"name"]] body:body];
    [alert addButtonWithTitle:L(@"切换默认网络")];
    [self present:alert choices:@[@"network"]];
}
- (void)finishHome:(NSString *)error note:(NSString *)note {
    self.busy=NO;
    self.languageMenu.enabled=self.refreshButton.enabled=self.configButton.enabled=self.dismissButton.enabled=YES;
    [self refresh:nil];
    if(error.length)[self message:L(@"操作未完成") detail:error];
    else if(!error && note.length)self.footnote.stringValue=note;
}
- (void)verifyNetwork:(NSDictionary *)service remaining:(int)remaining {
    NSArray *state=readState();
    if([state[4] isEqual:service[@"device"]]){
        [self finishHome:nil note:L(@"已核对默认网络。其他网络服务的相对顺序已保留。")];return;
    }
    if(!remaining){
        [self finishHome:nil note:L(@"已保存优先级，当前出口尚未切换。请核对 VPN 或网络状态。")];return;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,400*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        [self verifyNetwork:service remaining:remaining-1];
    });
}
- (NSString *)authorizeHome:(NSString *)action {
    NSString *source=authorizationScript(action);
    if(!source)return L(@"未知的操作，未修改设置。");
    NSDictionary *error=nil;
    NSAppleScript *script=[[NSAppleScript alloc] initWithSource:source];
    if([script executeAndReturnError:&error])return nil;
    return [error[NSAppleScriptErrorNumber] intValue]==-128?@"":(helperMessage(error[NSAppleScriptErrorMessage])?:L(@"请刷新后重试。"));
}
- (void)changeShare:(BOOL)eject {
    NSDictionary *p=self.bindings[self.shareKey];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        NSString *error=nil;
        NSString *result=shareRun(shareArgs(eject?@"eject":@"connect",p),&error);
        dispatch_async(dispatch_get_main_queue(),^{
            NSString *note=eject ? L(@"已弹出共享盘，自动挂载设置保留。") : L(@"已连接共享盘。");
            if ([result isEqual:@"cancelled"]) note=L(@"已取消连接。本次接入期间暂停自动重连。");
            [self finishHome:result?nil:(error?:L(@"共享盘操作未完成。")) note:note];
        });
    });
}
- (void)apply:(NSString *)action {
    NSArray *latest=readState();
    if(![latest isEqual:self.state]){
        [self refresh:nil];
        [self message:L(@"状态已变化") detail:L(@"已刷新窗口，请根据最新的网络和共享盘状态重新选择。")];return;
    }
    self.busy=YES;
    self.languageMenu.enabled=self.refreshButton.enabled=self.configButton.enabled=self.dismissButton.enabled=NO;
    for(NSSwitch *control in self.rowSwitches)control.enabled=NO;
    self.networkMenu.enabled=self.shareMenu.enabled=self.shareSettings.enabled=NO;
    if ([action isEqual:@"connect"]) self.values[2].stringValue=L(@"连接中");
    self.footnote.stringValue=L(@"正在处理并核对状态…");
    [self.window displayIfNeeded];
    if([action isEqual:@"network"]){
        NSDictionary *target=self.chosenNetwork;
        NSString *error=setPreferredService(self.networks,target);
        if(error)[self finishHome:error note:nil];
        else [self verifyNetwork:target remaining:10];
        return;
    }
    if([action isEqual:@"connect"] || [action isEqual:@"eject"]){
        [self changeShare:[action isEqual:@"eject"]];return;
    }
    NSString *error=[self authorizeHome:action];
    if(error){[self finishHome:error note:nil];return;}
    [self finishHome:nil note:L(@"已完成操作并重新读取状态。")];
    int key=0;
    if(![self.state[key] isEqual:[action hasSuffix:@"-on"]?@"on":@"off"])
        [self message:L(@"尚未确认切换结果") detail:L(@"任务状态与预期不符，请稍后刷新。")];
}
