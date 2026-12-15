// Editors and group metadata move together so that unfinished text survives sorting.
- (void)addGroupPage {
    NSScrollView *page=[self makeList:NSMakeRect(308,117,608,284)];
    [(NSTextView *)page.documentView setDelegate:self];
    [(NSTextView *)page.documentView setEditable:self.editing];
    [self.pages addObject:page];
    [self.config addSubview:page];
}
- (void)buildGroupControls {
    self.wifiButton=[self button:L(@"分流出口…") action:@selector(chooseGroupWiFi:)];
    self.wifiButton.frame=NSMakeRect(786,401,131,31);
    self.wifiButton.controlSize=NSControlSizeRegular;
    self.editGroupButton=[self button:L(@"编辑分组…") action:@selector(editGroup:)];
    self.deleteGroupButton=[self button:L(@"删除…") action:@selector(deleteGroup:)];
    self.editGroupButton.frame=NSMakeRect(618,431,110,36);
    self.deleteGroupButton.frame=NSMakeRect(717,431,90,36);
    self.editGroupButton.controlSize=self.deleteGroupButton.controlSize=NSControlSizeRegular;
    self.enabledLabel=textField(self.config,NSMakeRect(813,437,55,23),@"",13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.enabledLabel.alignment=NSTextAlignmentRight;
    self.groupSwitch=[[NSSwitch alloc] initWithFrame:NSMakeRect(873,436,44,26)];
    self.groupSwitch.target=self;
    self.groupSwitch.action=@selector(toggleGroup:);
    [self.config addSubview:self.groupSwitch];
}
- (void)updateGroupControls {
    NSInteger i=self.activeGroup;
    BOOL settings=i==(NSInteger)self.groups.count;
    self.wifiButton.hidden=settings || [self.groups[i][@"network"] isEqual:@"default"];
    self.explanation.frame=NSMakeRect(308,407,self.wifiButton.hidden?608:472,23);
    self.editGroupButton.hidden=settings || i<4;
    self.deleteGroupButton.hidden=settings || i<4 || !self.editing;
    self.enabledLabel.hidden=self.groupSwitch.hidden=settings;
    self.addGroupButton.enabled=self.groups.count<68;
    self.addGroupButton.toolTip=self.addGroupButton.enabled?L(@"新增一个按域名或 IP 分流的分组"):L(@"最多可新建 64 个分组");
    if(settings) {
        self.explanation.stringValue=L(@"此处设置适用于所有分组。按 IP 分流时，共用同一 IP 的连接也会受影响。");
        return;
    }
    NSDictionary *g=self.groups[i];
    BOOL enabled=[g[@"enabled"] boolValue];
    self.groupSwitch.state=enabled?NSControlStateValueOn:NSControlStateValueOff;
    self.groupSwitch.toolTip=L(@"仅修改草稿，预览并保存后生效");
    [self.groupSwitch setAccessibilityLabel:[L(@"启用分组 ") stringByAppendingString:displayGroupName(g)]];
    self.enabledLabel.stringValue=enabled?L(@"已启用"):L(@"已停用");
    NSString *detail;
    NSString *net=groupNetworkName(g);
    self.wifiButton.toolTip=[NSString stringWithFormat:L(@"当前出口为%@。点击可更改。"),net];
    if(!enabled)detail=i==3?L(@"此组已停用，受保护的 Google 规则仍然生效。"):L(@"本组已停用。保留现有规则，其他分组仍可匹配这些地址。");
    else if(i==1 || i==2)detail=[NSString stringWithFormat:L(@"%@  ·  仅在 %@ 运行时分流。"),net,displayGroupName(g)];
    else if(i==3)detail=L(@"这些域名、解析结果和 IP 规则优先走默认网络。请保留 Google 保护规则。");
    else if(messagingName(g[@"id"]) && ![g[@"network"] isEqual:@"default"])
        detail=[NSString stringWithFormat:L(@"%@  ·  同时检查%@客户端的公网连接。"),net,messagingName(g[@"id"])];
    else if(![g[@"network"] isEqual:@"default"])detail=[NSString stringWithFormat:L(@"%@  ·  分流指定的私网地址和符合条件的大陆公网 IP。"),net];
    else detail=L(@"默认网络  ·  这些域名、解析结果和 IP 规则优先使用系统默认连接。");
    self.explanation.stringValue=detail;
    self.explanation.toolTip=detail;
    self.groupTitle.frame=NSMakeRect(308,435,i<4?490:(self.editing?276:366),27);
    self.editGroupButton.frame=NSMakeRect(self.editing?593:685,431,120,36);
    self.groupTitle.toolTip=[NSString stringWithFormat:@"%@ · %@",displayGroupName(g),groupNetworkName(g)];
}
- (void)toggleGroup:(id)sender {
    NSInteger i=self.activeGroup;
    if(i<0 || i>=(NSInteger)self.groups.count)return;
    BOOL previous=[self.groups[i][@"enabled"] boolValue];
    if(!self.editing)[self editOrSave:nil];
    NSMutableDictionary *g=[self.groups[i] mutableCopy];
    g[@"enabled"]=@(!previous);
    self.groups[i]=[g copy];
    [self selectGroup:nil];
}
- (void)groupForm:(NSDictionary *)values creating:(BOOL)creating issue:(NSString *)issue {
    NSAlert *alert=[NSAlert new];
    alert.messageText=creating?L(@"新建分组"):L(@"编辑分组");
    NSString *appName=messagingName(values[@"id"]);
    alert.informativeText=issue ?: (appName ? [NSString stringWithFormat:L(@"此组绑定%@客户端。启用分流时也会检查直连 IP，停用或选默认网络会停止检查。"),appName] : L(@"可选默认网络、Wi-Fi、已连接的网线或 USB 热点。「指定 Wi-Fi」可多选已知网络。"));
    [alert addButtonWithTitle:creating?L(@"新建分组"):L(@"更新草稿")];
    [alert addButtonWithTitle:L(@"取消")];
    NSView *form = [[NSView alloc] initWithFrame:NSMakeRect(0,0,440,340)];
    textField(form, NSMakeRect(2, 310, 80, 22), L(@"分组名称"), 13, NSFontWeightMedium, NSColor.labelColor);
    NSTextField *name = [[NSTextField alloc] initWithFrame:NSMakeRect(86,307,205,27)];
    name.placeholderString = L(@"例如「设计工具」");
    name.usesSingleLineMode = YES;
    name.stringValue = displayGroupName(values);
    name.tag = 101;
    [name setAccessibilityLabel:L(@"分组名称")];
    [form addSubview:name];

    GroupIconPicker *icon = [[GroupIconPicker alloc] initWithFrame:NSMakeRect(0, 52, 440, 244)
                                                      selectedIcon:values[@"icon"]];
    icon.tag = 102;
    [form addSubview:icon];
    textField(form, NSMakeRect(2, 9, 80, 22), L(@"网络策略"), 13, NSFontWeightMedium, NSColor.labelColor);
    NSPopUpButton *network=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(82,3,358,32) pullsDown:NO];
    [network addItemsWithTitles:@[L(@"指定 Wi-Fi"),L(@"默认网络"),L(@"任意 Wi-Fi")]];
    [network selectItemAtIndex:[values[@"network"] isEqual:@"wifi"]?(wifiScope(values)[@"any"]?2:0):1];
    appendOutlets(network,values[@"network"]);
    network.tag=103; [network setAccessibilityLabel:L(@"网络策略")]; [form addSubview:network];
    NSButton *enabled=[NSButton checkboxWithTitle:L(@"启用分组") target:nil action:nil];
    enabled.frame=NSMakeRect(304,308,136,24);
    enabled.state=[values[@"enabled"] boolValue]?NSControlStateValueOn:NSControlStateValueOff;
    enabled.tag=104; [form addSubview:enabled];
    alert.accessoryView=form;
    alert.window.initialFirstResponder=name;
    __weak SwitchPanel *weakSelf=self;
    self.configAction=^{
        SwitchPanel *panel=weakSelf;
        if(!panel)return;
        NSString *clean=[name.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if ([clean isEqual:displayGroupName(values)]) clean=values[@"name"];
        NSDictionary *g=@{@"id":values[@"id"],@"name":clean,@"icon":icon.selectedIcon,
                          @"network":network.selectedItem.representedObject ?: (network.indexOfSelectedItem==1?@"default":@"wifi"),@"enabled":@(enabled.state==NSControlStateValueOn)};
        NSDictionary *scope=wifiScope(values);
        if(network.indexOfSelectedItem==0 && scope[@"any"])scope=@{};
        g=groupWithScope(g,network.indexOfSelectedItem==2?anyScope():scope);
        NSString *problem=nameIssue(clean,panel.groups,g[@"id"]);
        if (!problem && (creating || ![clean isEqual:panel.groups[panel.activeGroup][@"name"]]))
            problem=displayNameIssue(g,panel.groups);
        if(problem){ [panel groupForm:g creating:creating issue:problem];return; }
        if(network.indexOfSelectedItem==0 && !scope.count){
            [panel pickNetworksForGroup:g creating:creating];return;
        }
        [panel finishGroup:g creating:creating];
    };
    [self present:alert choices:@[@"groupForm"]];
}
- (void)pickNetworksForGroup:(NSDictionary *)g creating:(BOOL)creating {
    NSAlert *alert=[self confirmation:[NSString stringWithFormat:L(@"为「%@」选择 Wi-Fi"),displayGroupName(g)]
        body:L(@"勾选至少一个已知网络。取消将放弃本次分组更改。")];
    NSButton *ok=[alert addButtonWithTitle:creating?L(@"新建分组"):L(@"更新草稿")];
    WiFiPicker *picker=[[WiFiPicker alloc] initWithGroups:@[g] index:0 accept:ok];
    picker.applyAll.hidden=YES;
    picker.outlet.enabled=picker.mode.enabled=NO;
    alert.accessoryView=picker;
    __weak SwitchPanel *weakSelf=self;
    self.configAction=^{
        NSDictionary *selected=picker.selection;
        if(!selected[@"any"] && encodeScope(selected))
            [weakSelf finishGroup:groupWithScope(g,selected) creating:creating];
    };
    [self present:alert choices:@[@"config"]];
}
- (void)finishGroup:(NSDictionary *)g creating:(BOOL)creating {
    if(!self.editing)[self editOrSave:nil];
    if(creating){
        [self.groups addObject:g];
        [self addGroupPage];
        self.activeGroup=self.groups.count-1;
    } else self.groups[self.activeGroup]=g;
    self.search.stringValue=@"";
    [self selectGroup:nil];
    [self.window makeFirstResponder:self.pages[self.activeGroup].documentView];
}
- (void)addMessagingGroups:(id)sender {
    if(self.editing || self.busy || self.window.attachedSheet || !self.config)return;
    NSDictionary *base=unpackRules(self.baseline);
    NSMutableArray *groups=[base[@"groups"] mutableCopy], *lists=[base[@"lists"] mutableCopy];
    NSUInteger first=groups.count;
    for(NSDictionary *p in messagingPresets()) {
        if([[groups valueForKey:@"id"] containsObject:p[@"id"]])continue;
        NSString *name=p[@"name"];
        if(nameIssue(name, groups, p[@"id"]) || displayNameIssue(p,groups)) {
            [self message:L(@"已有同名分组") detail:[NSString stringWithFormat:L(@"请先将原有的「%@」改名并保存，再添加预设。原有规则已保留。"),L(name)]];
            return;
        }
        [groups addObject:@{@"id":p[@"id"],@"name":name,@"icon":p[@"icon"],@"network":@"wifi",@"wifiScope":anyScope(),@"enabled":@YES}];
        [lists addObject:p[@"hosts"]];
    }
    if(groups.count==first)return;
    NSDictionary *next=@{@"matches":base[@"matches"],@"groups":groups,@"lists":lists,@"periods":base[@"periods"],@"extraCN":base[@"extraCN"],@"wifiDNS":base[@"wifiDNS"]};
    NSString *problem=nil; NSInteger index=0;
    if(!encodeRules(next, NO, &problem, &index)){
        [self message:L(@"无法添加预设分组") detail:problem];return;
    }
    self.search.stringValue=@"";
    [self displayRules:next editing:YES];
    self.activeGroup=first;
    [self selectGroup:nil];
}
- (void)newGroup:(id)sender {
    if(self.groups.count>=68 || self.window.attachedSheet)return;
    NSString *identifier=[NSUUID.UUID.UUIDString.lowercaseString stringByReplacingOccurrencesOfString:@"-" withString:@""];
    [self groupForm:@{@"id":identifier,@"name":@"",@"icon":@"folder",@"network":@"wifi",@"wifiScope":anyScope(),@"enabled":@YES} creating:YES issue:nil];
}
- (void)editGroup:(id)sender {
    if(self.activeGroup>=4 && self.activeGroup<(NSInteger)self.groups.count)
        [self groupForm:self.groups[self.activeGroup] creating:NO issue:nil];
}
- (void)deleteGroup:(id)sender {
    NSInteger i=self.activeGroup;
    if(i<4 || i>=(NSInteger)self.groups.count)return;
    NSTextView *editor=self.pages[i].documentView;
    NSUInteger count=0;
    for(NSString *line in [editor.string componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet])
        if([line stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet].length)count++;
    NSAlert *alert=[self confirmation:[NSString stringWithFormat:L(@"删除分组「%@」？"),displayGroupName(self.groups[i])]
        body:[NSString stringWithFormat:L(@"将从草稿中移除本组及 %lu 条规则。保存后，这些目标将按其他有效规则或默认网络访问。取消编辑可放弃本次更改。"),(unsigned long)count]];
    __weak SwitchPanel *weakSelf=self;
    [self confirmConfig:alert button:L(@"从草稿删除") action:^{
        SwitchPanel *panel=weakSelf;
        if(!panel)return;
        if(!panel.editing)[panel editOrSave:nil];
        [panel.window makeFirstResponder:nil];
        [panel.pages[i] removeFromSuperview];
        [panel.pages removeObjectAtIndex:i];
        [panel.groups removeObjectAtIndex:i];
        panel.activeGroup=MIN(i,(NSInteger)panel.groups.count-1);
        panel.search.stringValue=@"";
        [panel selectGroup:nil];
    }];
}
- (void)moveGroup:(NSInteger)from to:(NSInteger)to {
    if(!self.editing || self.query.length || from<4 || to<4 || from>=(NSInteger)self.groups.count || to>=(NSInteger)self.groups.count)return;
    for(NSMutableArray *items in @[self.groups,self.pages]){
        id value=items[from];
        [items removeObjectAtIndex:from];
        [items insertObject:value atIndex:to];
    }
    self.activeGroup=to;
    [self selectGroup:nil];
}
- (void)menuNeedsUpdate:(NSMenu *)menu {
    if(menu!=self.sidebar.menu)return;
    [menu removeAllItems];
    NSInteger row=self.sidebar.clickedRow;
    if(row<0 || row>=(NSInteger)self.navRows.count || !self.navRows[row][@"group"] || self.navRows[row][@"range"])return;
    NSInteger index=[self.navRows[row][@"group"] integerValue];
    if(index>=(NSInteger)self.groups.count)return;
    NSArray *titles=@[[self.groups[index][@"enabled"] boolValue]?L(@"停用分组…"):L(@"启用分组…"),L(@"编辑分组…"),L(@"上移"),L(@"下移"),L(@"删除分组…")];
    for(int i=0;i<(index>=4?5:1);i++){
        NSMenuItem *item=[menu addItemWithTitle:titles[i] action:@selector(groupMenu:) keyEquivalent:@""];
        item.target=self; item.tag=i; item.representedObject=@(index);
        if(i==2 || i==3)item.enabled=!self.query.length && (i==2?index>4:index+1<(NSInteger)self.groups.count);
    }
}
- (void)groupMenu:(NSMenuItem *)sender {
    self.activeGroup=[sender.representedObject integerValue];
    [self selectGroup:nil];
    switch(sender.tag){
        case 0:[self toggleGroup:nil];break;
        case 1:[self editGroup:nil];break;
        case 2:case 3:
            if(!self.editing)[self editOrSave:nil];
            [self moveGroup:self.activeGroup to:self.activeGroup+(sender.tag==2?-1:1)];break;
        case 4:[self deleteGroup:nil];break;
    }
}
- (id<NSPasteboardWriting>)tableView:(NSTableView *)table pasteboardWriterForRow:(NSInteger)row {
    if(!self.editing || self.query.length || !self.navRows[row][@"group"])return nil;
    NSInteger i=[self.navRows[row][@"group"] integerValue];
    if(i<4 || i>=(NSInteger)self.groups.count)return nil;
    NSPasteboardItem *item=[NSPasteboardItem new];
    [item setString:self.groups[i][@"id"] forType:@"local.netswitch.group"];
    return item;
}
- (NSDragOperation)tableView:(NSTableView *)table validateDrop:(id<NSDraggingInfo>)info proposedRow:(NSInteger)row proposedDropOperation:(NSTableViewDropOperation)op {
    if(!self.editing || self.query.length || info.draggingSource!=self.sidebar || row<6 || row>(NSInteger)self.navRows.count)return NSDragOperationNone;
    [table setDropRow:row dropOperation:NSTableViewDropAbove];
    return NSDragOperationMove;
}
- (BOOL)tableView:(NSTableView *)table acceptDrop:(id<NSDraggingInfo>)info row:(NSInteger)row dropOperation:(NSTableViewDropOperation)op {
    if(![self tableView:table validateDrop:info proposedRow:row proposedDropOperation:op])return NO;
    NSString *key=[info.draggingPasteboard stringForType:@"local.netswitch.group"];
    if(!key)return NO;
    NSInteger from=[[self.groups valueForKey:@"id"] indexOfObject:key];
    if(from==NSNotFound || from<4)return NO;
    NSInteger to=row-2; // Both section headings precede the draggable rows.
    [self moveGroup:from to:to-(from<to)];
    return YES;
}
- (void)chooseGroupWiFi:(id)sender {
    NSInteger index=self.activeGroup;
    if(self.window.attachedSheet || self.busy || index<0 || index>=(NSInteger)self.groups.count)return;
    NSDictionary *group=self.groups[index];
    if([group[@"network"] isEqual:@"default"])return;
    NSAlert *alert=[self confirmation:[NSString stringWithFormat:L(@"为「%@」选择分流出口"),displayGroupName(group)]
        body:L(@"可选 Wi-Fi、已连接的网线或 USB 热点。各组独立分流，系统默认网络和共享盘不变。")];
    NSButton *ok=[alert addButtonWithTitle:L(@"更新草稿")];
    WiFiPicker *picker=[[WiFiPicker alloc] initWithGroups:self.groups index:index accept:ok];
    alert.accessoryView=picker;
    __weak SwitchPanel *weakSelf=self;
    self.configAction=^{
        SwitchPanel *panel=weakSelf;
        if(!panel)return;
        NSString *network=picker.outlet.selectedItem.representedObject;
        NSMutableDictionary *chosen=[group mutableCopy];
        chosen[@"network"]=network;
        if(isServiceNetwork(network)){
            if(![network isEqual:group[@"network"]])[panel finishGroup:groupWithScope(chosen,nil) creating:NO];
            return;
        }
        NSDictionary *selected=picker.selection;
        if(![network isEqual:@"wifi"] || !encodeScope(selected))return;
        NSMutableArray *updated=[panel.groups mutableCopy];
        for(NSUInteger i=0;i<updated.count;i++){
            NSDictionary *item=i==(NSUInteger)index?chosen:updated[i];
            if(![item[@"network"] isEqual:@"wifi"])continue;
            if(i==(NSUInteger)index || picker.applyAll.state==NSControlStateValueOn) {
                updated[i]=groupWithScope(item,selected);
            } else {
                NSMutableDictionary *prior=[wifiScope(item) mutableCopy];
                if(!selected[@"any"])for(NSString *key in prior.allKeys)if(picker.names[key])prior[key]=picker.names[key];
                updated[i]=groupWithScope(item,prior);
            }
        }
        if([updated isEqual:panel.groups])return;
        if(!panel.editing)[panel editOrSave:nil];
        panel.groups=updated;
        panel.activeGroup=index;
        panel.search.stringValue=@"";
        [panel selectGroup:nil];
    };
    [self present:alert choices:@[@"config"]];
}
