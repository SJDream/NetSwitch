// Known Wi-Fi names come only from the system list. Keep an old, missing
// selection visible so opening this panel never silently drops a rule.
@interface WiFiPicker : NSView <NSSearchFieldDelegate>
@property (strong) NSDictionary *names,*known,*priorNames;
@property (strong) NSMutableDictionary<NSString *,NSButton *> *boxes;
@property (strong) NSMutableSet<NSString *> *chosen;
@property (strong) NSButton *applyAll;
@property (strong) NSSegmentedControl *mode;
@property (weak) NSButton *accept;
@property (strong) NSTextField *statusLabel,*summary,*tip;
@property (strong) NSSearchField *search;
@property (strong) NSScrollView *scroll;
@property (strong) NSView *anyInfo;
@property (copy) NSString *currentKey;
- (instancetype)initWithGroups:(NSArray *)groups index:(NSUInteger)index accept:(NSButton *)accept;
- (NSDictionary *)selection;
@end
@implementation WiFiPicker
- (instancetype)initWithGroups:(NSArray *)groups index:(NSUInteger)index accept:(NSButton *)accept {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,462,374)]))return nil;
    self.accept=accept;
    self.priorNames=wifiScope(groups[index]);
    self.chosen=[NSMutableSet setWithArray:self.priorNames.allKeys];
    [self.chosen removeObject:@"any"];
    self.mode=[NSSegmentedControl segmentedControlWithLabels:@[L(@"任意 Wi-Fi"),L(@"指定 Wi-Fi")] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(validateChoice:)];
    self.mode.frame=NSMakeRect(0,340,462,32);
    self.mode.selectedSegment=self.priorNames[@"any"]?0:1;
    [self addSubview:self.mode];
    self.statusLabel=textField(self,NSMakeRect(3,309,455,22),@"",12,NSFontWeightMedium,NSColor.secondaryLabelColor);
    self.search=[[NSSearchField alloc] initWithFrame:NSMakeRect(0,271,375,30)];
    self.search.placeholderString=L(@"搜索系统已知 Wi-Fi");
    self.search.delegate=self;
    self.search.target=self;self.search.action=@selector(filter:);
    [self addSubview:self.search];
    NSButton *refresh=[NSButton buttonWithTitle:L(@"刷新") target:self action:@selector(reload:)];
    refresh.frame=NSMakeRect(379,271,86,31);[self addSubview:refresh];
    self.scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(0,84,462,179)];
    self.scroll.hasVerticalScroller=YES; self.scroll.autohidesScrollers=YES;self.scroll.borderType=NSBezelBorder;
    [self addSubview:self.scroll];
    self.anyInfo=[[NSView alloc] initWithFrame:NSMakeRect(0,84,462,221)];
    [self addSubview:self.anyInfo];
    symbol(self.anyInfo,NSMakeRect(1,132,26,25),@"wifi",NSColor.controlAccentColor);
    textField(self.anyInfo,NSMakeRect(36,132,414,23),L(@"跟随当前无线连接"),15,NSFontWeightMedium,NSColor.labelColor);
    textField(self.anyInfo,NSMakeRect(36,103,420,23),L(@"无需登记网络。切换 Wi-Fi 后，本组会使用新网关。"),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    textField(self.anyInfo,NSMakeRect(36,78,420,23),L(@"未连接 Wi-Fi 时使用默认网络。共享盘仍需单独绑定。"),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.applyAll=[NSButton checkboxWithTitle:L(@"将相同选择应用到所有 Wi-Fi 分组") target:self action:@selector(validateChoice:)];
    self.applyAll.frame=NSMakeRect(2,51,456,24);[self addSubview:self.applyAll];
    self.summary=textField(self,NSMakeRect(2,25,458,20),@"",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.tip=textField(self,NSMakeRect(2,1,458,20),@"",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    [self reload:nil];
    return self;
}
- (void)reload:(id)sender {
    self.known=knownWiFi();
    self.currentKey=activeSSIDKey();
    NSMutableDictionary *n=[self.known mutableCopy];
    for(NSString *key in self.chosen)if(!n[key])n[key]=self.names[key]?:self.priorNames[key];
    self.names=n;
    self.statusLabel.stringValue=self.known.count?[NSString stringWithFormat:L(@"系统已知 Wi-Fi (%lu)  ·  %@"),(unsigned long)self.known.count,
        self.currentKey && n[self.currentKey]?[L(@"当前连接  ") stringByAppendingString:n[self.currentKey]]:L(@"未识别当前名称，可离线选择")]:L(@"无法读取系统已知 Wi-Fi，请刷新。原选择已保留。");
    [self filter:nil]; [self validateChoice:nil];
}
- (void)controlTextDidChange:(NSNotification *)note { [self filter:nil]; }
- (void)filter:(id)sender {
    NSMutableArray *top=[NSMutableArray array],*others=[NSMutableArray array];
    for(NSString *key in alphabeticalWiFi(self.names)){
        if(self.search.stringValue.length && ![self.names[key] localizedCaseInsensitiveContainsString:self.search.stringValue])continue;
        [([self.chosen containsObject:key]?top:others) addObject:key];
    }
    [top addObjectsFromArray:others];
    CGFloat height=MAX(177,top.count*34+8);
    NSView *rows=[[NSView alloc] initWithFrame:NSMakeRect(0,0,440,height)];
    self.boxes=[NSMutableDictionary dictionary];
    if(!top.count)textField(rows,NSMakeRect(15,85,403,22),L(@"没有匹配的已知网络"),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    NSInteger i=0;
    for(NSString *key in top){
        CGFloat y=height-34-34*i++;
        NSButton *box=[NSButton checkboxWithTitle:self.names[key] target:self action:@selector(toggleNetwork:)];
        box.frame=NSMakeRect(12,y,307,26);box.state=[self.chosen containsObject:key];
        box.toolTip=self.names[key];box.identifier=key;
        box.enabled=self.mode.selectedSegment==1;
        self.boxes[key]=box;[rows addSubview:box];
        BOOL online=[key isEqual:self.currentKey];
        NSString *tag=online?L(@"当前连接"):(!self.known[key]?L(@"原有配置"):@"");
        if(tag.length){
            NSTextField *badge=textField(rows,NSMakeRect(320,y+3,112,20),tag,12,NSFontWeightMedium,online?NSColor.systemGreenColor:NSColor.secondaryLabelColor);
            badge.alignment=NSTextAlignmentRight;
        }
    }
    self.scroll.documentView=rows;
    [rows scrollPoint:NSMakePoint(0,height)];
}
- (void)toggleNetwork:(NSButton *)sender {
    if(sender.state)[self.chosen addObject:sender.identifier];else [self.chosen removeObject:sender.identifier];
    [self validateChoice:nil];
}
- (NSDictionary *)selection {
    if(self.mode.selectedSegment==0)return anyScope();
    NSMutableDictionary *result=[NSMutableDictionary dictionary];
    for(NSString *key in self.chosen)result[key]=self.names[key];
    return [result copy];
}
- (void)validateChoice:(id)sender {
    BOOL any=self.mode.selectedSegment==0;
    self.search.hidden=self.scroll.hidden=any;self.anyInfo.hidden=!any;
    for(NSButton *b in self.boxes.allValues)b.enabled=!any;
    self.tip.stringValue=any?L(@"包括公共 Wi-Fi。仅分流符合大陆地址筛选条件的连接。"):L(@"名称来自系统已知网络。仅匹配勾选的名称。");
    BOOL valid=any || (self.chosen.count>0 && self.chosen.count<=16);
    self.accept.enabled=valid;
    self.summary.textColor=valid?NSColor.secondaryLabelColor:NSColor.systemRedColor;
    NSString *scope=any?L(@"任意 Wi-Fi"):[NSString stringWithFormat:L(@"已选 %lu 个"),(unsigned long)self.chosen.count];
    self.summary.stringValue=valid?[NSString stringWithFormat:@"%@  ·  %@",scope,self.applyAll.state?L(@"替换所有 Wi-Fi 分组的选择，不影响共享盘。"):L(@"只修改本组。搜索或刷新会保留勾选。")]:L(@"请选择 1 至 16 个 Wi-Fi。");
}
@end
