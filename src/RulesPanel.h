#import "Sidebar.h"
#import "GroupActions.h"
// Configuration and the overview share one window. Drafts only live in memory.
- (void)swapPage:(NSView *)view size:(NSSize)size {
    [self.window makeFirstResponder:nil];
    NSRect old=self.window.frame;
    self.window.contentView=view;
    [self.window setContentSize:size];
    NSRect r=self.window.frame;
    r.origin.x=round(NSMidX(old)-r.size.width/2);
    r.origin.y=round(NSMidY(old)-r.size.height/2);
    NSRect screen=(self.window.screen ?: NSScreen.mainScreen).visibleFrame;
    r.origin.x=MAX(NSMinX(screen),MIN(r.origin.x,NSMaxX(screen)-r.size.width));
    r.origin.y=MAX(NSMinY(screen),MIN(r.origin.y,NSMaxY(screen)-r.size.height));
    [self.window setFrame:r display:YES];
}
- (NSScrollView *)makeList:(NSRect)frame {
    NSScrollView *scroll=[NSTextView scrollableTextView];
    scroll.frame=frame;
    scroll.borderType=NSBezelBorder;
    scroll.hasVerticalScroller=YES;
    scroll.autohidesScrollers=YES;
    NSTextView *editor=scroll.documentView;
    editor.richText=NO;
    editor.importsGraphics=NO;
    editor.editable=NO;
    editor.selectable=YES;
    editor.allowsUndo=YES;
    editor.font=[NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightRegular];
    editor.textContainerInset=NSMakeSize(10,10);
    editor.automaticQuoteSubstitutionEnabled=NO;
    editor.automaticDashSubstitutionEnabled=NO;
    editor.automaticSpellingCorrectionEnabled=NO;
    editor.automaticLinkDetectionEnabled=NO;
    editor.automaticTextReplacementEnabled=NO;
    editor.continuousSpellCheckingEnabled=NO;
    editor.smartInsertDeleteEnabled=NO;
    editor.usesFindPanel=YES;
    return scroll;
}
- (void)showConfig:(id)sender {
    if (self.config || self.hostsPage || self.busy || self.window.attachedSheet) return;
    if(needsSetup()){[self showSetup:sender];return;}
    NSString *rev=nil, *raw=currentRules(&rev);
    self.checkBaseline=installedChecks();
    if(!checkedRules(raw) || !self.checkBaseline) {
        [self message:L(@"无法核对当前配置") detail:L(@"后台组件或规则格式已经变化。为避免覆盖已有设置，本次未进入编辑。")];
        return;
    }
    self.baseline=raw; self.revision=rev;
    self.config=[[NSView alloc] initWithFrame:NSMakeRect(0,0,938,566)];
    [self swapPage:self.config size:NSMakeSize(938,566)];
    self.window.title=L(@"网络分流开关 · 配置");
    self.configTitle=textField(self.config,NSMakeRect(22,509,340,32),L(@"分流配置"),22,NSFontWeightSemibold,NSColor.labelColor);
    self.modeLabel=textField(self.config,NSMakeRect(622,512,292,22),@"",13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.modeLabel.alignment=NSTextAlignmentRight;
    textField(self.config,NSMakeRect(22,479,894,23),L(@"按分组选择 Wi-Fi、网线或 USB 热点。境外、归属不明的公网 IP 和受保护的 Google 服务沿用默认网络。"),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    [self buildSidebar];
    self.groupTitle=textField(self.config,NSMakeRect(308,435,310,27),@"",18,NSFontWeightSemibold,NSColor.labelColor);
    self.explanation=textField(self.config,NSMakeRect(308,407,608,23),@"",13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.pages=[NSMutableArray array];
    self.groups=[NSMutableArray array];
    [self buildGroupControls];
    self.networkPane=[[NSView alloc] initWithFrame:NSMakeRect(308,117,608,284)];
    [self.config addSubview:self.networkPane];
    NSArray *rows=@[L(@"未匹配流量"),L(@"共享盘配置"),checkNames()[0],checkNames()[1],L(@"网站与自定义组解析"),L(@"应用和默认网络解析"),L(@"域名解析")];
    NSArray *details=@[@"",L(@"在概览中选择网络，单独设置地址、自动挂载和检查间隔"),@"",@"",@"",@"",@""];
    NSMutableArray *menus=[NSMutableArray array], *fields=[NSMutableArray array];
    for(NSInteger i=0;i<7;i++) {
        if(i==3)continue;
        CGFloat y=i==0?253:226-(i>3?i-1:i)*41;
        textField(self.networkPane,NSMakeRect(2,y,166,23),rows[i],13,NSFontWeightMedium,NSColor.secondaryLabelColor);
        if(i==0) {
            self.fallbackMenu=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(167,y-3,406,30) pullsDown:NO];
            [self.fallbackMenu addItemsWithTitles:fallbackOptions()];
            self.fallbackMenu.target=self;self.fallbackMenu.action=@selector(selectGroup:);
            [self.fallbackMenu setAccessibilityLabel:L(@"未匹配流量")];
            [self.networkPane addSubview:self.fallbackMenu];
            self.fallbackNote=textField(self.networkPane,NSMakeRect(168,y-24,439,21),@"",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
        } else if(i==6) {
            self.wifiDNSButton=[NSButton checkboxWithTitle:L(@"按分流网络选择 DNS") target:self action:@selector(selectGroup:)];
            self.wifiDNSButton.frame=NSMakeRect(167,y+1,437,23);
            self.wifiDNSButton.toolTip=L(@"按分组出口为符合条件的域名及其子域名临时指定 DNS。");
            [self.networkPane addSubview:self.wifiDNSButton];
        } else if(i==2) {
            NSTextField *field=[[NSTextField alloc] initWithFrame:NSMakeRect(169,y-1,84,26)];
            field.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightRegular];
            field.alignment=NSTextAlignmentRight;
            field.usesSingleLineMode=YES;
            field.delegate=self;
            field.toolTip=L(@"请输入 5 到 3600 之间的整数秒数");
            [field setAccessibilityLabel:[rows[i] stringByAppendingString:L(@"（秒）")]];
            [self.networkPane addSubview:field];
            [fields addObject:field];
            textField(self.networkPane,NSMakeRect(262,y,340,23),
                L(@"秒     检查各出口并更新路由（默认 10 秒）"),
                12,NSFontWeightRegular,NSColor.secondaryLabelColor);
        } else if(i==4 || i==5) {
            NSPopUpButton *menu=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(167,y-3,146,30) pullsDown:NO];
            for(NSNumber *period in periods(i-4)) [menu addItemWithTitle:periodName(period)];
            menu.target=self; menu.action=@selector(selectGroup:);
            [self.networkPane addSubview:menu];
            [menus addObject:menu];
        } else {
            NSTextField *label=textField(self.networkPane,NSMakeRect(168,y,436,23),details[i],13,NSFontWeightRegular,NSColor.labelColor);
            label.selectable=YES;
            label.toolTip=details[i];
        }
        if(i<6) {
            NSBox *sep=[[NSBox alloc] initWithFrame:NSMakeRect(2,y-(i==0?31:8),605,1)];
            sep.boxType=NSBoxSeparator; [self.networkPane addSubview:sep];
        }
    }
    self.checkFields=fields;
    self.frequencies=menus;
    self.hint=textField(self.config,NSMakeRect(308,80,608,24),@"",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.expandBtn=[self button:L(@"展开为域名") action:@selector(expandPatterns:)];
    self.expandBtn.frame=NSMakeRect(774,77,146,32);
    self.expandBtn.controlSize=NSControlSizeRegular;
    self.backBtn=[self button:L(@"返回概览") action:@selector(leaveConfig:)];
    self.editBtn=[self button:L(@"编辑配置") action:@selector(editOrSave:)];
    self.messagingButton=[self button:L(@"添加微信与企业微信") action:@selector(addMessagingGroups:)];
    self.messagingButton.frame=NSMakeRect(18,18,272,40);
    self.messagingButton.toolTip=L(@"将尚未添加的微信、企业微信分组载入草稿，可预览后保存。");
    self.restoreBtn=[self button:L(@"恢复上一版…") action:@selector(revertDraft:)];
    self.resetBtn=[self button:L(@"恢复初始值…") action:@selector(revertDraft:)];
    self.backBtn.frame=NSMakeRect(613,18,136,40);
    self.editBtn.frame=NSMakeRect(756,18,164,40);
    self.restoreBtn.frame=NSMakeRect(18,18,165,40);
    self.resetBtn.frame=NSMakeRect(187,18,170,40);
    [self displayRules:unpackRules(raw) editing:NO];
}
- (void)displayRules:(NSDictionary *)values editing:(BOOL)editing {
    [self displayRules:values checks:self.checkBaseline editing:editing];
}
- (void)displayRules:(NSDictionary *)values checks:(NSArray *)checks editing:(BOOL)editing {
    [self.window makeFirstResponder:nil];
    self.editing=editing;
    [self.fallbackMenu selectItemAtIndex:[values[@"extraCN"] boolValue]?1:0];
    self.fallbackMenu.enabled=editing;
    self.wifiDNSButton.state=[values[@"wifiDNS"] boolValue]?NSControlStateValueOn:NSControlStateValueOff;
    self.wifiDNSButton.enabled=editing;
    self.pending=nil;
    BOOL settings=self.groups.count && self.activeGroup==(NSInteger)self.groups.count;
    NSString *key=self.activeGroup<(NSInteger)self.groups.count?self.groups[self.activeGroup][@"id"]:nil;
    self.ruleSource=values;
    self.groups=[values[@"groups"] mutableCopy];
    NSUInteger found=key?[[self.groups valueForKey:@"id"] indexOfObject:key]:NSNotFound;
    self.activeGroup=settings?self.groups.count:(found==NSNotFound?0:found);
    while(self.pages.count>self.groups.count){
        [self.pages.lastObject removeFromSuperview];
        [self.pages removeLastObject];
    }
    while(self.pages.count<self.groups.count)[self addGroupPage];
    for (NSUInteger i=0;i<self.groups.count;i++) {
        NSTextView *view=self.pages[i].documentView;
        view.editable=editing;
        view.string=[values[@"lists"][i] componentsJoinedByString:@"\n"];
        [view setSelectedRange:NSMakeRange(0,0)];
        [view scrollRangeToVisible:NSMakeRange(0,0)];
        [view.undoManager removeAllActionsWithTarget:view];
    }
    for(int i=0;i<2;i++) {
        [self.frequencies[i] selectItemAtIndex:[periods(i) indexOfObject:values[@"periods"][i]]];
        self.frequencies[i].enabled=editing;
        if(i==0){self.checkFields[i].stringValue=[checks[i] stringValue]; self.checkFields[i].enabled=editing;}
    }
    self.configTitle.stringValue=editing ? L(@"编辑分流配置") : L(@"当前分流配置");
    self.editBtn.title=editing ? L(@"预览更改…") : L(@"编辑配置");
    self.backBtn.title=editing ? L(@"取消编辑") : L(@"返回概览");
    self.restoreBtn.hidden=self.resetBtn.hidden=!editing;
    NSMutableArray *missing=[NSMutableArray array];
    for(NSDictionary *item in messagingPresets())
        if(![[self.groups valueForKey:@"id"] containsObject:item[@"id"]])[missing addObject:L(item[@"name"])];
    self.messagingButton.hidden=editing || !missing.count;
    self.messagingButton.title=[L(@"添加") stringByAppendingString:[missing componentsJoinedByString:L(@"与")]];
    self.restoreBtn.enabled=previousSettings(self.checkBaseline)!=nil;
    self.restoreBtn.toolTip=self.restoreBtn.enabled ? L(@"将上次保存前的规则和检查间隔载入草稿") : L(@"第一次保存配置后会生成备份");
    [self selectGroup:nil];
}
- (NSDictionary *)draft {
    NSMutableArray *a=[NSMutableArray array];
    for(NSScrollView *page in self.pages) {
        NSTextView *v=page.documentView;
        [a addObject:[v.string componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet]];
    }
    NSArray *freq=@[periods(0)[self.frequencies[0].indexOfSelectedItem],periods(1)[self.frequencies[1].indexOfSelectedItem]];
    return @{@"source":self.ruleSource,@"groups":[self.groups copy],@"lists":a,@"periods":freq,@"extraCN":@(self.fallbackMenu.indexOfSelectedItem==1),@"wifiDNS":@(self.wifiDNSButton.state==NSControlStateValueOn)};
}
- (BOOL)hasEdits {
    if(!self.editing)return NO;
    for(int i=0;i<1;i++)
        if(![self.checkFields[i].stringValue isEqual:self.checkBaseline[i].stringValue])return YES;
    NSDictionary *orig=unpackRules(self.baseline);
    if([orig[@"wifiDNS"] boolValue]!=(self.wifiDNSButton.state==NSControlStateValueOn))return YES;
    if([orig[@"extraCN"] boolValue]!=(self.fallbackMenu.indexOfSelectedItem==1))return YES;
    if(![orig[@"groups"] isEqual:self.groups] || ![orig[@"matches"] isEqual:self.ruleSource[@"matches"]])return YES;
    for(NSUInteger i=0;i<self.groups.count;i++)
        if(![[(NSTextView *)self.pages[i].documentView string] isEqual:[orig[@"lists"][i] componentsJoinedByString:@"\n"]])return YES;
    for(int i=0;i<2;i++) if([periods(i) indexOfObject:orig[@"periods"][i]]!=(NSUInteger)self.frequencies[i].indexOfSelectedItem)return YES;
    return NO;
}
- (void)textDidChange:(NSNotification *)notification { if(self.hostsPage)[self updateHostsState];else [self selectGroup:nil]; }
- (void)selectGroup:(id)sender {
    NSInteger selected=self.activeGroup;
    if(selected<0 || selected>(NSInteger)self.pages.count)return;
    BOOL settings=selected==(NSInteger)self.pages.count;
    for(NSInteger i=0;i<(NSInteger)self.pages.count;i++) self.pages[i].hidden=selected!=i;
    [self updateSidebar];
    self.networkPane.hidden=!settings;
    [self updateGroupControls];
    self.fallbackNote.stringValue=self.fallbackMenu.indexOfSelectedItem==1?L(@"检查当前用户的公网连接。境外、Google 和未知地址仍走默认网络。"):L(@"不额外检查其他应用的连接，已启用的分组规则仍然生效。");
    self.hint.stringValue=settings ? (self.wifiDNSButton.state==NSControlStateValueOn ?
        L(@"出口 DNS 检查失败时恢复系统解析。浏览器安全 DNS 可能绕过此设置。") :
        L(@"使用系统默认 DNS。公网地址须同时匹配两份大陆 IPv4 地址库。")) :
        self.editing ? L(@"每行一个域名、网址、IPv4 或私网段。可写 *.example.com、192.168.*.* 或 10.0.0.0/24。") :
        L(@"按目标 IP 分流。同一 IP 上的其他网站或应用也可能使用相同网络。");
    NSString *text=settings?@"":[(NSTextView *)self.pages[selected].documentView string];
    self.expandBtn.hidden=settings || !self.editing ||
        [text rangeOfString:@"(?m)^[ \\t]*[*][.]" options:NSRegularExpressionSearch].location==NSNotFound;
    self.hint.frame=NSMakeRect(308,80,self.expandBtn.hidden?608:462,24);
    if(!self.expandBtn.hidden)self.hint.stringValue=L(@"仅合并已知子域名。预览可核对清单，展开后可逐条编辑。");
    self.hint.textColor=NSColor.secondaryLabelColor;
    for(int i=0;i<1;i++) {
        BOOL ok=checkSeconds(self.checkFields[i].stringValue)!=nil;
        self.checkFields[i].textColor=ok ? NSColor.labelColor : NSColor.systemRedColor;
        if(settings && !ok) {
            self.hint.textColor=NSColor.systemRedColor;
            self.hint.stringValue=L(@"检查间隔须为 5 到 3600 的整数秒数，不含单位、小数或前导零。");
        }
    }
    BOOL dirty=[self hasEdits];
    self.modeLabel.stringValue=self.editing ? (dirty ? L(@"有未保存的更改") : L(@"编辑中")) : L(@"查看模式  ·  ⌘R 重新读取");
    self.modeLabel.textColor=self.editing ? NSColor.controlAccentColor : NSColor.secondaryLabelColor;
    self.editBtn.enabled=!self.editing || dirty;

}
- (void)expandPatterns:(id)sender {
    if(!self.editing || self.busy || self.window.attachedSheet || self.expandBtn.hidden)return;
    NSUInteger i=self.activeGroup, total=0;
    NSString *problem=nil;
    NSMutableArray *hosts=[NSMutableArray array];
    if(!encodeGroupNames([self draft],i,NO,NO,nil,&total,&problem,hosts)){
        [self message:L(@"请检查分组配置") detail:problem];return;
    }
    NSTextView *view=self.pages[i].documentView;
    [self.window makeFirstResponder:view];
    [view insertText:[hosts componentsJoinedByString:@"\n"] replacementRange:NSMakeRange(0,view.string.length)];
    [view setSelectedRange:NSMakeRange(0,0)];
    [view scrollRangeToVisible:view.selectedRange];
    [self selectGroup:nil];
}
- (void)previewShortcut:(id)sender {
    if(self.hostsPage){[self previewHosts:sender];return;}
    if (self.config && self.editing && self.editBtn.enabled) [self editOrSave:sender];
}
- (BOOL)validateMenuItem:(NSMenuItem *)item {
    if(item.action==@selector(focusSearch:)) return self.config && !self.window.attachedSheet;
    if(item.action==@selector(previewShortcut:)) return (self.hostsPage?[self hostsDirty]:(self.config && self.editing && self.editBtn.enabled)) && !self.window.attachedSheet;
    if(item.action==@selector(showConfig:) || item.action==@selector(showHosts:)) return !self.hostsPage && !self.config && !self.busy && !self.window.attachedSheet;
    if(item.action==@selector(refresh:)) return !self.editing && !self.busy && !self.window.attachedSheet;
    return YES;
}
- (void)reloadRules {
    NSString *rev=nil,*raw=currentRules(&rev);
    NSDictionary *values=checkedRules(raw);
    NSArray *checks=installedChecks();
    if(!values || !checks) { [self message:L(@"无法重新读取配置") detail:L(@"当前显示上次读取的内容，未覆盖任何规则。")];return; }
    self.revision=rev; self.baseline=raw; self.checkBaseline=checks;
    [self displayRules:values editing:NO];
}
- (void)confirmConfig:(NSAlert *)alert button:(NSString *)button action:(void (^)(void))action {
    [alert addButtonWithTitle:button];
    self.configAction=action;
    [self present:alert choices:@[@"config"]];
}
- (void)leaveConfig:(id)sender {
    if (self.busy || self.window.attachedSheet) return;
    if(self.editing) {
        if (![self hasEdits]) { [self displayRules:unpackRules(self.baseline) editing:NO];return; }
        NSAlert *alert=[self confirmation:L(@"放弃未保存的修改？") body:L(@"本次修改将被丢弃。已保存的配置和当前网络不会改变。")];
        __weak SwitchPanel *weakSelf=self;
        [self confirmConfig:alert button:L(@"放弃修改") action:^{[weakSelf displayRules:unpackRules(weakSelf.baseline) editing:NO];}];
        return;
    }
    [self swapPage:self.home size:homeSize()];
    self.window.title=L(@"网络分流开关");
    self.sidebar.delegate=nil; self.sidebar.dataSource=nil; self.sidebar=nil; self.navRows=nil; self.search=nil;
    self.config=nil; self.ruleSource=nil; self.pages=nil; self.groups=nil; self.frequencies=nil; self.networkPane=nil; self.configAction=nil;
    [self refresh:nil];
}
- (void)revertDraft:(id)sender {
    BOOL backup=sender==self.restoreBtn;
    NSArray *snapshot=backup ? previousSettings(self.checkBaseline) : @[checkedRules(initialRules),defaultChecks()];
    NSDictionary *data=snapshot.firstObject;
    if(!data){ [self message:L(@"无法读取备份") detail:L(@"没有可用的上一版配置，草稿已保留。")];return; }
    NSAlert *alert=[self confirmation:backup ? L(@"将上一版载入草稿？") : L(@"将初始配置载入草稿？") body:L(@"这会替换草稿中的所有分组、开关、规则、检查间隔和解析频率。预览并确认保存后，后台才会使用这份配置。")];
    __weak SwitchPanel *weakSelf=self;
    [self confirmConfig:alert button:L(@"载入草稿") action:^{[weakSelf displayRules:data checks:snapshot[1] editing:YES];}];
}
- (void)editOrSave:(id)sender {
    if(self.busy || self.window.attachedSheet) return;
    if(!self.editing) {
        NSTextView *page=self.activeGroup<(NSInteger)self.pages.count ? self.pages[self.activeGroup].documentView : nil;
        NSRange match=page.selectedRange;
        [self displayRules:unpackRules(self.baseline) editing:YES];
        if(page) {
            [self.window makeFirstResponder:page];
            if(NSMaxRange(match)<=page.string.length) {
                [page setSelectedRange:match];
                [page scrollRangeToVisible:match];
            }
        }
        return;
    }
    NSMutableArray *intervals=[NSMutableArray array];
    for(int i=0;i<1;i++) {
        NSNumber *value=checkSeconds(self.checkFields[i].stringValue);
        if(!value) {
            self.search.stringValue=@"";
            self.activeGroup=self.pages.count; [self selectGroup:nil];
            [self.window makeFirstResponder:self.checkFields[i]];
            [self message:L(@"请检查时间间隔") detail:[checkNames()[i] stringByAppendingString:L(@"须填写 5 到 3600 之间的整数秒数。")]];
            return;
        }
        [intervals addObject:value];
    }
    [intervals addObject:self.checkBaseline[1]]; // Share timing belongs to the network binding.
    BOOL changedChecks=![intervals isEqual:self.checkBaseline];
    NSString *error=nil; NSInteger index=0;
    NSString *next=encodeRules([self draft],NO,&error,&index);
    if(!next) {
        self.search.stringValue=@"";self.activeGroup=index;[self selectGroup:nil];
        [self message:L(@"请检查分组配置") detail:error];return;
    }
    if([unpackRules(next) isEqual:unpackRules(self.baseline)])next=self.baseline;
    BOOL changedRules=![next isEqual:self.baseline];
    if(!changedRules && !changedChecks){
        if([self.revision isEqual:networkV55]) {
            NSAlert *alert=[self confirmation:L(@"更新后台？") body:L(@"更新分流后台以支持 DNS 异常回退，保留现有配置和备份。")];
            __weak SwitchPanel *weakSelf=self;
            [self confirmConfig:alert button:L(@"更新后台…") action:^{[weakSelf saveDraft:next checks:intervals];}];
        } else {
            [self message:L(@"没有实际更改") detail:L(@"忽略空行、网址路径和大小写后，配置与原来相同。")];
        }
        return;
    }
    NSMutableArray *lines=[NSMutableArray array];
    for(int i=0;i<2;i++) if(![intervals[i] isEqual:self.checkBaseline[i]])
        [lines addObject:[NSString stringWithFormat:L(@"%@   %@ 秒 → %@ 秒"),checkNames()[i],self.checkBaseline[i],intervals[i]]];
    if(changedRules) [lines addObject:changes(unpackRules(self.baseline),unpackRules(next))];
    NSString *delta=[lines componentsJoinedByString:@"\n"];
    NSMutableString *impact=[L(@"确认后需要管理员授权。保存前会备份上一版，重启后沿用新设置。") mutableCopy];
    if(changedChecks) {
        [impact appendString:L(@"\n\n间隔有变的已开启任务将重新加载并立即检查一次。停用的任务仍停用，不会弹出共享盘。")];
        [impact appendString:L(@"检查越频繁，后台开销越大。间隔越长，切换网络的等待时间越长。")];
    }
    if(changedRules) {
        if(self.wifiDNSButton.state==NSControlStateValueOn && ![unpackRules(self.baseline)[@"wifiDNS"] boolValue])
            [impact appendString:L(@"\n\n将通过各分组出口的 DNS 查询符合条件的域名。临时规则也覆盖其子域名，不更改全局 DNS。")];
        if(self.fallbackMenu.indexOfSelectedItem==1 && ![unpackRules(self.baseline)[@"extraCN"] boolValue])
            [impact appendString:L(@"\n\n将定期查看当前用户各应用的 IPv4 连接地址。未列入分组的大陆公网 IP 也可能经任意已连接的 Wi-Fi 访问。首次连接可能仍走默认网络。不会读取通信内容。")];
        [impact appendString:L(@"\n\n分流开启后按新规则更新路由，共用 IP 的其他应用也可能受影响。")];
        if(![self.revision isEqual:networkV4]) [impact appendString:L(@"本次会更新路由脚本以识别新规则。不会改变共享盘绑定。")];
    }
    for(NSDictionary *g in unpackRules(next)[@"groups"]) {
        if(messagingName(g[@"id"]) && ![g[@"network"] isEqual:@"default"] && [g[@"enabled"] boolValue]) {
            [impact appendString:L(@"\n\n已启用的微信类分组也会检查对应客户端和辅助进程的公网连接。只分流符合条件的大陆 IPv4，不读取聊天内容。")];
            break;
        }
    }
    NSAlert *alert=[self confirmation:L(@"保存以下配置更改？") body:impact];
    NSScrollView *diff=[self makeList:NSMakeRect(0,0,460,MIN(175,46+21*[delta componentsSeparatedByString:@"\n"].count))];
    [(NSTextView *)diff.documentView setString:delta];
    alert.accessoryView=diff;
    self.pending=next;
    __weak SwitchPanel *weakSelf=self;
    [self confirmConfig:alert button:L(@"确认保存…") action:^{[weakSelf saveDraft:next checks:intervals];}];
}
- (void)saveDraft:(NSString *)next checks:(NSArray *)intervals {
    NSString *revision=nil,*now=currentRules(&revision);
    if (![now isEqual:self.baseline] || ![revision isEqual:self.revision] || !checkedRules(next) || ![installedChecks() isEqual:self.checkBaseline]) {
        [self message:L(@"配置已变化，未保存") detail:L(@"草稿已保留。请先复制需要的内容，取消编辑并按 ⌘R 读取最新配置。")];return;
    }
    NSString *source=saveScript(revision,now,next,self.checkBaseline,intervals);
    if(!source){ [self message:L(@"未能保存") detail:L(@"检查间隔无效，请检查输入。")];return; }
    self.busy=YES;
    NSAppleScript *script=[[NSAppleScript alloc] initWithSource:source];
    NSDictionary *error=nil;
    NSAppleEventDescriptor *result=[script executeAndReturnError:&error];
    self.busy=NO;
    if(!result) {
        if([error[NSAppleScriptErrorNumber] integerValue]!=-128)
            [self message:L(@"未能完成保存") detail:helperMessage(error[NSAppleScriptErrorMessage]) ?: L(@"请检查管理员授权。草稿仍保留在窗口内。")];
        return;
    }
    BOOL upgradeOnly=[revision isEqual:networkV55] && [now isEqual:next] && [self.checkBaseline isEqual:intervals];
    NSString *expected=[now isEqual:next] && !upgradeOnly ? self.revision : networkV4;
    if(![currentRules(&revision) isEqual:next] || ![revision isEqual:expected] || ![installedChecks() isEqual:intervals]) {
        [self message:L(@"保存后无法核对配置") detail:L(@"请重新读取配置，检查磁盘上的实际内容。")];return;
    }
    self.baseline=next; self.revision=revision; self.checkBaseline=intervals;
    [self displayRules:checkedRules(next) editing:NO];
    self.modeLabel.stringValue=upgradeOnly ? L(@"分流后台已更新") : L(@"已保存并核对  ·  已备份上一版");
}
