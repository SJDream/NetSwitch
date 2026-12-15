#import <AppKit/AppKit.h>
#import <unistd.h>
#import <sys/sysctl.h>
#import "PortableData.h"
#import "SwitchCore.h"
#import "Localization.h"
#import "NetworkServices.h"

static NSSize homeSize(void) { return NSMakeSize(532,489); }

static NSString *shellQuote(NSString *value) {
    NSString *escaped = [value stringByReplacingOccurrencesOfString:@"'" withString:@"'\\''"];
    return [NSString stringWithFormat:@"'%@'", escaped];
}

static NSString *shellCommand(NSString *action) {
    return [NSString stringWithFormat:@"/bin/zsh -fc %@ NetSwitchControl %@", shellQuote(core), action];
}

static NSString *appleQuote(NSString *text) {
    NSString *escaped = [text stringByReplacingOccurrencesOfString:@"\\" withString:@"\\\\"];
    return [escaped stringByReplacingOccurrencesOfString:@"\"" withString:@"\\\""];
}

#import "RulesModel.h"
#import "ShareModel.h"
#import "HostsModel.h"
#import "AccountRuntime.h"
#import "ShareMount.h"

static NSString *authorizationScript(NSString *action) {
    NSString *message=@{
        @"install":L(@"为当前账户安装后台任务"),
        @"routes-on":L(@"开启网站与应用自动分流，保留自动挂载设置。"),
        @"routes-off":L(@"停用网站与应用分流，保留共享盘连接和自动挂载设置。"),
    }[action];
    if(!message || ([action isEqual:@"install"] && !accountInstall))return nil;
    NSString *command=[action isEqual:@"install"] ?
        [NSString stringWithFormat:@"/bin/zsh -fc %@ NetSwitchSetup",shellQuote(accountInstall)] : shellCommand(action);
    NSMutableArray *chunks=[NSMutableArray array];
    for(NSUInteger i=0;i<command.length;i+=8000){
        NSString *part=[command substringWithRange:NSMakeRange(i,MIN((NSUInteger)8000,command.length-i))];
        [chunks addObject:[NSString stringWithFormat:@"\"%@\"",appleQuote(part)]];
    }
    return [NSString stringWithFormat:@"with timeout of 120 seconds\ndo shell script (%@) with prompt \"%@\" with administrator privileges\nend timeout",[chunks componentsJoinedByString:@" & "],message];
}
static NSArray<NSString *> *readState(void) {
    NSTask *task = [NSTask new];
    task.executableURL = [NSURL fileURLWithPath:@"/bin/zsh"];
    task.arguments = @[@"-fc",core,@"NetSwitchControl",@"status"];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    if (![task launchAndReturnError:nil]) return nil;
    NSData *data = [pipe.fileHandleForReading readDataToEndOfFile];
    [task waitUntilExit];
    if (task.terminationStatus) return nil;
    NSString *result = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    NSMutableArray *words = [NSMutableArray array];
    for (NSString *word in [result componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet]) {
        if (word.length) [words addObject:word];
    }
    if (words.count < 4) return nil;
    if (words.count == 4) [words addObject:@"—"];
    return words;
}

static NSString *label(NSString *code) {
    return @{@"on":L(@"已开启"), @"off":L(@"已停用"), @"mixed":L(@"待同步"), @"unknown":L(@"无法读取")}[code] ?: L(@"未知");
}

static NSString *networkName(NSString *dev) {
    if ([dev hasPrefix:@"utun"]) return @"VPN";
    if(accountMode)return [dev isEqual:wifiDevice]?@"Wi-Fi":([dev isEqual:@"—"]?L(@"暂未连接"):dev);
    return @{@"en0":@"Wi-Fi", @"en21":@"iPad USB", @"en17":L(@"USB 有线网络"),
             @"en14":L(@"USB 有线网络"), @"en19":L(@"USB 有线网络"), @"—":L(@"暂未连接")}[dev] ?: dev;
}

static BOOL both(NSArray *s, NSString *mode) {
    return [s[0] isEqualToString:mode] && [s[1] isEqualToString:mode];
}

static NSTextField *textField(NSView *view, NSRect frame, NSString *value, CGFloat size,
                              NSFontWeight weight, NSColor *color) {
    NSTextField *field = [NSTextField labelWithString:value];
    field.frame = frame;
    field.font = [NSFont systemFontOfSize:size weight:weight];
    field.textColor = color;
    field.lineBreakMode = NSLineBreakByTruncatingTail;
    [view addSubview:field];
    return field;
}

static NSImageView *symbol(NSView *view, NSRect frame, NSString *name, NSColor *color) {
    NSImageView *image = [[NSImageView alloc] initWithFrame:frame];
    NSImage *icon = [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
    image.image = [icon imageWithSymbolConfiguration:
        [NSImageSymbolConfiguration configurationWithPointSize:frame.size.height-2 weight:NSFontWeightMedium]];
    image.contentTintColor = color;
    image.imageScaling = NSImageScaleProportionallyUpOrDown;
    [view addSubview:image];
    return image;
}

#import "GroupIconPicker.h"
#import "WiFiPicker.h"

@interface GroupRow : NSTableRowView
@end
@implementation GroupRow
- (NSBackgroundStyle)interiorBackgroundStyle { return NSBackgroundStyleNormal; }
- (void)drawSelectionInRect:(NSRect)dirtyRect {
    [[NSColor.controlAccentColor colorWithAlphaComponent:0.16] setFill];
    [[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,2,1) xRadius:8 yRadius:8] fill];
}
@end

@interface SwitchPanel : NSObject <NSApplicationDelegate, NSWindowDelegate, NSTextViewDelegate, NSTableViewDelegate, NSTableViewDataSource, NSMenuDelegate, NSSearchFieldDelegate>
@property (strong) NSWindow *window;
@property (strong) NSButton *hostsButton,*hostsSave,*hostsReload,*hostsRestore,*hostsFlush;
@property (strong) NSView *hostsPage;
@property (strong) NSTextView *hostsEditor;
@property (strong) NSTextField *hostsStatus;
@property (copy) NSString *hostsBaseline;
@property (strong) NSTextField *heading, *subtitle, *footnote;
@property (strong) NSImageView *badge;
@property (strong) NSArray<NSTextField *> *values;
@property (strong) NSButton *dismissButton, *refreshButton;
@property (strong) NSTextField *refreshLabel;
@property (strong) NSArray<NSSwitch *> *rowSwitches;
@property (strong) NSButton *wifiDNSButton;
@property (strong) NSPopUpButton *networkMenu,*shareMenu,*fallbackMenu;
@property (strong) NSTextField *fallbackNote;
@property (strong) NSButton *shareSettings,*migrationButton,*identityButton;
@property (strong) CLLocationManager *location;
@property (copy) NSDictionary *knownNetworks;
@property BOOL needsMigration, needsBackendUpdate;
@property (strong) NSTextField *shareLabel;
@property (copy) NSDictionary *bindings,*shareNames,*devices,*onlineKeys;
@property (copy) NSString *shareRaw,*shareKey;
@property (copy) NSArray *shareChecks;
@property (copy) NSDictionary *networks, *chosenNetwork;
@property (copy) NSArray<NSString *> *state;
@property BOOL busy, approvedExit, shareMounted;
@property (strong) NSPopUpButton *languageMenu;
@property (strong) NSView *home, *config, *networkPane;
@property (strong) NSTableView *sidebar;
@property (strong) NSSearchField *search;
@property (strong) NSTextField *groupTitle, *sectionTitle, *emptySearch;
@property (copy) NSArray<NSDictionary *> *navRows;
@property NSInteger activeGroup;
@property BOOL updatingSidebar;
@property (strong) NSMutableArray<NSScrollView *> *pages;
@property (strong) NSMutableArray<NSDictionary *> *groups;
@property (strong) NSButton *wifiButton, *settingsButton, *messagingButton, *addGroupButton, *editGroupButton, *deleteGroupButton;
@property (strong) NSSwitch *groupSwitch;
@property (strong) NSTextField *enabledLabel;
@property (strong) NSArray<NSPopUpButton *> *frequencies;
@property (strong) NSArray<NSTextField *> *checkFields;
@property (copy) NSArray<NSNumber *> *checkBaseline;
@property (strong) NSTextField *configTitle, *explanation, *hint, *modeLabel;
@property (strong) NSButton *configButton, *expandBtn, *editBtn, *backBtn, *restoreBtn, *resetBtn;
@property (copy) NSDictionary *ruleSource;
@property (copy) NSString *baseline, *revision, *pending;
@property BOOL editing;
@property (copy) void (^configAction)(void);
@end

@implementation SwitchPanel
- (NSButton *)button:(NSString *)name action:(SEL)action {
    NSButton *button = [NSButton buttonWithTitle:name target:self action:action];
    button.bezelStyle = NSBezelStyleRounded;
    button.controlSize = NSControlSizeLarge;
    [self.window.contentView addSubview:button];
    return button;
}

- (void)buildWindow {
    self.window = [[NSWindow alloc] initWithContentRect:(NSRect){NSZeroPoint,homeSize()}
        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
        backing:NSBackingStoreBuffered defer:NO];
    self.window.delegate = self;
    self.window.releasedWhenClosed = NO;
    [self.window center];
    [self buildHome];
}

- (void)buildHome {
    self.window.title = L(@"网络分流开关");
    NSView *content = [[NSView alloc] initWithFrame:(NSRect){NSZeroPoint,homeSize()}];
    self.window.contentView = content;
    self.home = content;
    self.badge = symbol(content, NSMakeRect(25,422,31,31), @"network", NSColor.controlAccentColor);
    self.heading = textField(content,NSMakeRect(66,421,232,30),L(@"正在读取状态"),21,NSFontWeightSemibold,NSColor.labelColor);
    self.configButton = [self button:L(@"查看与编辑配置…") action:@selector(showConfig:)];
    self.configButton.frame = NSMakeRect(303,418,160,38);
    self.configButton.controlSize = NSControlSizeRegular;
    self.configButton.toolTip = L(@"查看域名、IP 规则和刷新频率（⌘,）");
    self.refreshButton = [NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:@"arrow.clockwise"
        accessibilityDescription:L(@"刷新网络与状态")] target:self action:@selector(refresh:)];
    self.refreshButton.frame = NSMakeRect(471,420,38,33);
    self.refreshButton.bezelStyle = NSBezelStyleTexturedRounded;
    self.refreshButton.toolTip = L(@"刷新在线网络、默认网络和三个开关的状态（⌘R）");
    [content addSubview:self.refreshButton];
    self.subtitle = textField(content,NSMakeRect(26,389,484,23),@"",13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    NSBox *box = [[NSBox alloc] initWithFrame:NSMakeRect(24,117,484,269)];
    box.boxType = NSBoxCustom;
    box.titlePosition = NSNoTitle;
    box.contentViewMargins = NSZeroSize;
    box.cornerRadius = 12;
    box.borderWidth = 0.7;
    box.borderColor = NSColor.separatorColor;
    box.fillColor = NSColor.controlBackgroundColor;
    [content addSubview:box];
    NSArray *keys = @[L(@"自动分流"),L(@"自动挂载"),L(@"共享盘"),L(@"默认网络")];
    NSArray *icons = @[@"arrow.triangle.branch",@"arrow.triangle.2.circlepath",@"externaldrive",@"globe"];
    NSMutableArray *values=[NSMutableArray array], *switches=[NSMutableArray array];
    for(NSUInteger i=0;i<4;i++){
        CGFloat y=[@[@233,@62,@15,@186][i] doubleValue];
        symbol(box.contentView,NSMakeRect(14,y+1,21,19),icons[i],NSColor.secondaryLabelColor);
        NSTextField *caption=textField(box.contentView,NSMakeRect(44,y-1,i==3?160:217,22),keys[i],14,NSFontWeightRegular,NSColor.labelColor);
        if(i==2)self.shareLabel=caption;
        if(i<3){
            NSTextField *value=textField(box.contentView,NSMakeRect(264,y-1,140,22),L(@"读取中"),13,NSFontWeightMedium,NSColor.secondaryLabelColor);
            value.alignment=NSTextAlignmentRight;
            [values addObject:value];
            NSSwitch *control=[[NSSwitch alloc] initWithFrame:NSMakeRect(418,y-3,44,27)];
            control.enabled=NO;
            control.tag=i;
            control.target=self;
            control.action=@selector(toggleRow:);
            [control setAccessibilityLabel:keys[i]];
            control.toolTip=@[L(@"调整网站和应用分流，保留共享盘连接"),L(@"只调整所选网络，不弹出已挂载的共享盘"),L(@"在访达连接或正常弹出共享盘，不改动自动挂载设置")][i];
            [box.contentView addSubview:control];
            [switches addObject:control];
            NSBox *separator=[[NSBox alloc] initWithFrame:NSMakeRect(44,y-14,420,1)];
            separator.boxType=NSBoxSeparator;
            if(i!=2)[box.contentView addSubview:separator];
        } else {
            self.networkMenu=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(210,y-6,258,32) pullsDown:NO];
            self.networkMenu.target=self;
            self.networkMenu.action=@selector(chooseNetwork:);
            self.networkMenu.enabled=NO;
            [self.networkMenu setAccessibilityLabel:L(@"默认网络")];
            [box.contentView addSubview:self.networkMenu];
        }
    }
    NSBox *divider=[[NSBox alloc] initWithFrame:NSMakeRect(14,169,454,1)];
    divider.boxType=NSBoxSeparator;[box.contentView addSubview:divider];
    textField(box.contentView,NSMakeRect(16,136,290,22),L(@"按网络管理共享盘"),13,NSFontWeightSemibold,NSColor.labelColor);
    self.shareMenu=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(12,95,338,34) pullsDown:NO];
    self.shareMenu.target=self;self.shareMenu.action=@selector(renderShare:);
    [self.shareMenu setAccessibilityLabel:L(@"共享盘所属网络")];
    self.shareMenu.toolTip=L(@"查看指定网络的设置，不会切换默认网络");
    [box.contentView addSubview:self.shareMenu];
    self.shareSettings=[NSButton buttonWithTitle:L(@"设置…") target:self action:@selector(editShare:)];
    self.shareSettings.frame=NSMakeRect(356,95,114,34);[box.contentView addSubview:self.shareSettings];
    self.identityButton=[NSButton buttonWithTitle:L(@"识别当前 Wi-Fi…") target:self action:@selector(authorizeWiFi:)];
    self.identityButton.frame=NSMakeRect(316,131,157,30);
    self.identityButton.controlSize=NSControlSizeSmall;
    [box.contentView addSubview:self.identityButton];
    self.migrationButton=[self button:L(@"导入共享盘绑定…") action:@selector(confirmMigration:)];
    self.migrationButton.controlSize=NSControlSizeRegular;
    self.migrationButton.frame=NSMakeRect(19,56,224,32);self.migrationButton.hidden=YES;
    self.values=values;
    self.rowSwitches=switches;
    self.footnote=textField(content,NSMakeRect(26,91,480,21),@"",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.refreshLabel=textField(content,NSMakeRect(26,69,480,21),@"",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
    symbol(content,NSMakeRect(25,26,20,20),@"globe",NSColor.secondaryLabelColor);
    self.languageMenu=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(51,19,172,34) pullsDown:NO];
    [self.languageMenu addItemsWithTitles:@[L(@"跟随系统"),@"简体中文",@"繁體中文",@"English"]];
    [self.languageMenu selectItemAtIndex:[languageChoices() indexOfObject:languageChoice ?: @"system"]];
    self.languageMenu.target=self;
    self.languageMenu.action=@selector(changeLanguage:);
    self.languageMenu.toolTip=L(@"界面语言");
    [self.languageMenu setAccessibilityLabel:L(@"界面语言")];
    [content addSubview:self.languageMenu];
    self.hostsButton=[self button:@"Hosts…" action:@selector(showHosts:)];
    self.hostsButton.frame=NSMakeRect(251,16,96,40);
    self.hostsButton.toolTip=L(@"查看和编辑系统 hosts，强制刷新 DNS");
    self.dismissButton=[self button:L(@"关闭窗口") action:@selector(dismiss:)];
    self.dismissButton.toolTip=L(@"关掉这个窗口，保留当前设置（⌘W）");
    self.dismissButton.keyEquivalent=@"\r";
    self.dismissButton.frame=NSMakeRect(355,16,158,40);
}

- (void)renderNetworks {
    [self.networkMenu removeAllItems];
    NSString *current=self.state[4];
    NSArray *online=self.networks[@"online"];
    NSInteger selected=-1;
    for(NSDictionary *entry in online){
        NSString *name=entry[@"name"];
        if([[online filteredArrayUsingPredicate:[NSPredicate predicateWithFormat:@"name == %@",name]] count]>1)
            name=[NSString stringWithFormat:@"%@ (%@)",name,entry[@"device"]];
        NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:name action:nil keyEquivalent:@""];
        item.representedObject=entry;
        item.toolTip=[NSString stringWithFormat:@"%@ · %@",entry[@"name"],entry[@"device"]];
        if([entry[@"device"] isEqual:current])selected=self.networkMenu.numberOfItems;
        [self.networkMenu.menu addItem:item];
    }
    self.networkMenu.autoenablesItems=NO;
    if(selected<0){
        NSString *name=current?networkName(current):L(@"未获取默认网络");
        [self.networkMenu insertItemWithTitle:name atIndex:0];
        [self.networkMenu itemAtIndex:0].enabled=NO;
        selected=0;
    }
    [self.networkMenu selectItemAtIndex:selected];
    self.networkMenu.enabled=online.count>0 && !self.busy;
    self.networkMenu.toolTip=online.count?L(@"选择已连接的网络作为系统首选。点右上角刷新或按 ⌘R 更新列表。"):L(@"没有可选的在线服务，请连接网络后按 ⌘R 刷新。");
}
- (void)render:(NSArray *)s {
    self.state=s.count==5?s:nil;
    BOOL routing=[self.state[0] isEqual:@"on"], automatic=[self.state[1] isEqual:@"on"];
    BOOL retained=both(self.state,@"off") && [self.state[3] isEqual:@"yes"];
    BOOL ready=self.state && ![self.state containsObject:@"unknown"] && ![self.state containsObject:@"mixed"];
    self.heading.stringValue=!self.state?L(@"暂时无法读取状态"):!ready?L(@"请核对后台状态"):routing?L(@"自动分流已开启"):L(@"自动分流已停用");
    self.badge.contentTintColor=!ready?NSColor.systemOrangeColor:routing?NSColor.systemGreenColor:NSColor.secondaryLabelColor;
    self.subtitle.stringValue=!ready?L(@"请刷新状态。待同步的任务可通过对应开关重新启用。") :
        !routing && automatic?L(@"网站使用默认网络，后台仅维护共享盘路由和自动挂载。") :
        retained?L(@"已保留共享盘专用路由，其他连接使用默认网络。") :
        routing?L(@"按组选择 Wi-Fi、网线或 USB 热点。共享盘单独设置。"):L(@"网站使用系统默认网络，可单独连接共享盘。");
    self.rowSwitches[0].state=routing;
    self.rowSwitches[0].enabled=self.state && ![self.state[0] isEqual:@"unknown"] && !self.busy;
    self.values[0].stringValue=self.state?label(s[0]):L(@"无法读取");
    self.values[0].textColor=routing?NSColor.systemGreenColor:NSColor.secondaryLabelColor;
    self.migrationButton.hidden=!self.needsMigration;
    self.migrationButton.enabled=ready && !self.busy;
    self.refreshLabel.hidden=self.needsMigration;
    [self renderNetworks];
    [self renderShare:nil];
    [self renderSetup];
}
- (void)refresh:(id)sender {
    if(self.busy || self.window.attachedSheet)return;
    if(self.hostsPage){if(sender)[self reloadHosts:sender];return;}
    if(self.config){
        if(!self.editing && sender)[self reloadRules];
        return;
    }
    self.networks=connectedServices();
    if(needsSetup()){
        self.state=@[@"off",@"off",@"no",@"no",[readState() lastObject]?:@"—"];
        self.bindings=@{}; self.shareChecks=nil;
    } else {
        self.state=readState();
        [self reloadShareNetworks];
    }
    [self render:self.state];
    NSDateFormatter *formatter=[NSDateFormatter new];
    formatter.dateFormat=@"HH:mm:ss";
    self.refreshLabel.stringValue=self.networks?[NSString stringWithFormat:L(@"上次刷新 %@  ·  %lu 个可选网络"),[formatter stringFromDate:NSDate.date],(unsigned long)[self.networks[@"online"] count]]:L(@"网络列表读取失败，请按 ⌘R 重试");
}

- (void)message:(NSString *)heading detail:(NSString *)detail {
    NSAlert *alert = [NSAlert new];
    alert.messageText = heading;
    alert.informativeText = detail;
    [alert addButtonWithTitle:L(@"好")];
    [alert beginSheetModalForWindow:self.window completionHandler:nil];
}

// Return and Escape are safe in every confirmation sheet.
- (NSAlert *)confirmation:(NSString *)heading body:(NSString *)body {
    NSAlert *alert = [NSAlert new];
    alert.messageText = heading;
    alert.informativeText = body;
    [alert addButtonWithTitle:L(@"取消")];
    return alert;
}

- (void)present:(NSAlert *)alert choices:(NSArray<NSString *> *)actions {
    for (NSButton *button in alert.buttons) button.keyEquivalent = @"";
    // Return accepts a name field only in the draft editor. All confirmations default to cancel.
    BOOL form=[actions.firstObject isEqual:@"groupForm"];
    alert.buttons.firstObject.keyEquivalent = @"\r";
    id monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *event) {
        if (event.window == alert.window && event.keyCode == 53) {
            [alert.window.sheetParent endSheet:alert.window returnCode:(form?NSAlertSecondButtonReturn:NSAlertFirstButtonReturn)];
            return nil;
        }
        return event;
    }];
    [alert beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result) {
        if (monitor) [NSEvent removeMonitor:monitor];
        NSInteger index = result - (form?NSAlertFirstButtonReturn:NSAlertSecondButtonReturn);
        if (index<0 || (NSUInteger)index >= actions.count) {
            self.configAction=nil;
            self.pending=nil;
            return;
        }
        NSString *action = actions[index];
        if (form || [action isEqual:@"config"]) {
            void (^callback)(void) = self.configAction;
            self.configAction = nil;
            if (callback) dispatch_async(dispatch_get_main_queue(),callback);
            return;
        }
        if ([action isEqualToString:@"dismiss"]) {
            self.approvedExit = YES;
            [NSApp terminate:nil];
            return;
        }
        dispatch_async(dispatch_get_main_queue(), ^{ [self apply:action]; });
    }];
    alert.window.defaultButtonCell = alert.buttons.firstObject.cell;
}

- (void)dismiss:(id)sender {
    [self.window performClose:sender];
}

- (BOOL)canClosePanel {
    if (self.busy || self.window.attachedSheet) return NO;
    if (![self hasEdits] && ![self hostsDirty]) return YES;

    if (self.window.miniaturized) [self.window deminiaturize:nil];
    NSAlert *alert = [self confirmation:L(@"放弃修改并关闭窗口？")
                                   body:L(@"未保存的修改会丢失。原有分流规则、自动挂载和共享盘连接都将保留。")];
    [[alert addButtonWithTitle:L(@"放弃并关闭窗口")] setHasDestructiveAction:YES];
    [self present:alert choices:@[@"dismiss"]];
    return NO;
}

#import "ShareActions.h"
#import "HomeActions.h"
#import "AccountSetup.h"

#import "RulesPanel.h"
#import "HostsPanel.h"
- (BOOL)windowShouldClose:(NSWindow *)sender {
    return [self canClosePanel];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return YES;
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender {
    return (self.approvedExit || [self canClosePanel]) ? NSTerminateNow : NSTerminateCancel;
}
- (void)applicationDidBecomeActive:(NSNotification *)note {
    if (self.window && !self.busy && !self.window.attachedSheet) [self refresh:nil];
}
- (void)buildMenu {
    NSMenu *menu = [NSMenu new];
    NSMenuItem *appItem = [menu addItemWithTitle:self.window.title action:NULL keyEquivalent:@""];
    NSMenu *appMenu = [[NSMenu alloc] initWithTitle:self.window.title];
    appItem.submenu = appMenu;
    [appMenu addItemWithTitle:L(@"查看与编辑配置…") action:@selector(showConfig:) keyEquivalent:@","].target=self;
    [appMenu addItemWithTitle:L(@"Hosts 与 DNS…") action:@selector(showHosts:) keyEquivalent:@"H"].target=self;
    [appMenu addItemWithTitle:L(@"刷新状态") action:@selector(refresh:) keyEquivalent:@"r"].target = self;
    [appMenu addItemWithTitle:L(@"最小化") action:@selector(performMiniaturize:) keyEquivalent:@"m"].target = self.window;
    [appMenu addItemWithTitle:self.dismissButton.title action:@selector(dismiss:) keyEquivalent:@"w"].target = self;
    [appMenu addItem:NSMenuItem.separatorItem];
    [appMenu addItemWithTitle:L(@"退出控制面板") action:@selector(terminate:) keyEquivalent:@"q"].target = NSApp;
    NSMenuItem *editItem=[menu addItemWithTitle:L(@"编辑") action:NULL keyEquivalent:@""];
    NSMenu *edit=[[NSMenu alloc] initWithTitle:L(@"编辑")];
    editItem.submenu=edit;
    [edit addItemWithTitle:L(@"撤销") action:@selector(undo:) keyEquivalent:@"z"];
    [edit addItemWithTitle:L(@"重做") action:@selector(redo:) keyEquivalent:@"Z"];
    [edit addItem:NSMenuItem.separatorItem];
    [edit addItemWithTitle:L(@"剪切") action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:L(@"复制") action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:L(@"粘贴") action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:L(@"全选") action:@selector(selectAll:) keyEquivalent:@"a"];
    [edit addItem:NSMenuItem.separatorItem];
    [edit addItemWithTitle:L(@"搜索分组、域名和 IP…") action:@selector(focusSearch:) keyEquivalent:@"f"].target=self;
    [edit addItemWithTitle:L(@"预览配置更改…") action:@selector(previewShortcut:) keyEquivalent:@"s"].target=self;
    NSApp.mainMenu = menu;
}

- (void)changeLanguage:(NSPopUpButton *)sender {
    if (self.busy || self.config || self.hostsPage || self.window.attachedSheet) return;
    NSInteger index=sender.indexOfSelectedItem;
    if (index<0 || index>=(NSInteger)languageChoices().count) return;
    selectLanguage(languageChoices()[index]);
    [NSUserDefaults.standardUserDefaults setObject:languageChoice forKey:languagePreference];
    [self buildHome];
    [self buildMenu];
    [self refresh:nil];
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
    [self buildWindow];
    [self buildMenu];
    [self refresh:nil];
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    if(needsSetup())[self showSetup:nil];
}
@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        selectLanguage([NSUserDefaults.standardUserDefaults stringForKey:languagePreference]);
#if !NETSWITCH_PROFILE_BUILD
        if(!prepareAccount())return 1;
#else
        // Legacy profile builds are explicitly bound to their existing installation.
        if(![NSUserName() isEqualToString:@"sampleuser"] || getuid()!=501)return 1;
#endif
        if (argc == 2 && !strcmp(argv[1], "--share-session"))
            return getuid() && geteuid() == getuid() && shareSessionReady() ? 0 : 1;
        if (argc == 5 && (!strcmp(argv[1], "--mount-silent") || !strcmp(argv[1], "--mount-manual"))) {
            if (!getuid() || geteuid() != getuid()) return 1;
            return mountBoundShare(@(argv[2]), @(argv[3]), @(argv[4]), !strcmp(argv[1], "--mount-silent"));
        }
        if(argc==2 && (!strcmp(argv[1],"--wifi-key") || !strcmp(argv[1],"--read-ssid"))){
            if(!getuid() || geteuid()!=getuid())return 1;
            BOOL reader=!strcmp(argv[1],"--read-ssid");
            NSString *key=reader?activeSSIDKey():backgroundWiFiKey();
            if(!key){if(reader)puts("-");return 1;}
            puts(key.UTF8String);return 0;
        }
        if(argc==2 && (!strcmp(argv[1],"--check-legacy-share") || !strcmp(argv[1],"--open-legacy-share"))){
            if(accountMode || !getuid() || geteuid()!=getuid())return 1;
            NSString *error=nil;
            NSString *answer=shareRun(@[@(argv[1]+2)],&error);
            if(!answer){fprintf(stderr,"%s\n",error.UTF8String?:"无法检查共享盘。");return 1;}
            if(answer.length)puts(answer.UTF8String);
            return 0;
        }
        if (argc==2 && strcmp(argv[1],"--status")==0) {
            if(needsSetup()){puts("setup-required");return 0;}
            for (NSString *action in @[@"routes-on",@"routes-off"]) {
                NSDictionary *err = nil;
                NSAppleScript *script = [[NSAppleScript alloc] initWithSource:authorizationScript(action)];
                if (![script compileAndReturnError:&err]) { NSLog(@"%@",err); return 2; }
            }
            NSArray *state = readState();
            if (!state) return 1;
            puts([[state componentsJoinedByString:@" "] UTF8String]);
            return 0;
        }
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
#if !NETSWITCH_PROFILE_BUILD
        if(!needsSetup())rememberReader();
#endif
        __attribute__((objc_precise_lifetime)) SwitchPanel *panel = [SwitchPanel new];
        NSApp.delegate = panel;
        [NSApp run];
        return 0;
    }
}
