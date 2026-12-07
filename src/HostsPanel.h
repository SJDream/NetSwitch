// Hosts is an independent page. Editing it never saves a routing draft.
- (BOOL)hostsDirty {
    return self.hostsPage && ![self.hostsEditor.string isEqual:self.hostsBaseline];
}
- (void)updateHostsState {
    BOOL dirty=[self hostsDirty];
    self.hostsSave.enabled=dirty && !self.busy;
    self.hostsReload.enabled=!self.busy;
    self.hostsFlush.enabled=!self.busy;
    self.hostsStatus.textColor=dirty?NSColor.controlAccentColor:NSColor.secondaryLabelColor;
    self.hostsStatus.stringValue=dirty?L(@"有未保存的更改  ·  ⌘S 预览"):L(@"已读取当前文件");
}
- (void)loadHostsFile {
    NSString *text=readHosts(NO);
    if(!text){[self message:L(@"无法读取 hosts") detail:L(@"请确认 /etc/hosts 是可读的 UTF-8 普通文件，大小不超过 1 MB。")];return;}
    self.hostsBaseline=text;
    self.hostsEditor.string=text;
    [self.hostsEditor.undoManager removeAllActionsWithTarget:self.hostsEditor];
    [self.hostsEditor setSelectedRange:NSMakeRange(0,0)];
    [self.hostsEditor scrollRangeToVisible:NSMakeRange(0,0)];
    self.hostsRestore.enabled=readHosts(YES)!=nil;
    [self updateHostsState];
}
- (void)showHosts:(id)sender {
    if(self.hostsPage || self.config || self.busy || self.window.attachedSheet)return;
    self.hostsPage=[[NSView alloc] initWithFrame:NSMakeRect(0,0,818,538)];
    [self swapPage:self.hostsPage size:NSMakeSize(818,538)];
    self.window.title=L(@"网络分流开关 · Hosts");
    textField(self.hostsPage,NSMakeRect(24,483,365,31),L(@"系统 Hosts"),22,NSFontWeightSemibold,NSColor.labelColor);
    self.hostsStatus=textField(self.hostsPage,NSMakeRect(390,486,402,24),@"",13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.hostsStatus.alignment=NSTextAlignmentRight;
    textField(self.hostsPage,NSMakeRect(25,451,760,24),L(@"/etc/hosts   ·   每行填写 IP 地址和主机名。用空格或制表符分隔，用 # 添加注释。"),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    NSScrollView *scroll=[self makeList:NSMakeRect(24,107,770,335)];
    self.hostsEditor=scroll.documentView;
    self.hostsEditor.editable=YES;
    self.hostsEditor.delegate=self;
    self.hostsEditor.automaticTextCompletionEnabled=NO;
    [self.hostsEditor setAccessibilityLabel:L(@"系统 hosts 文件内容")];
    [self.hostsPage addSubview:scroll];
    textField(self.hostsPage,NSMakeRect(25,74,770,24),L(@"保存会备份上一版并刷新 DNS。单独刷新只使用已保存的文件。已建立的连接可能需要重新打开。"),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.hostsReload=[self button:L(@"重新读取") action:@selector(reloadHosts:)];
    self.hostsReload.frame=NSMakeRect(18,17,108,40);
    self.hostsRestore=[self button:L(@"载入上一版…") action:@selector(restoreHosts:)];
    self.hostsRestore.frame=NSMakeRect(129,17,152,40);
    self.hostsFlush=[self button:L(@"强制刷新 DNS…") action:@selector(flushHosts:)];
    self.hostsFlush.frame=NSMakeRect(285,17,173,40);
    NSButton *back=[self button:L(@"返回概览") action:@selector(leaveHosts:)];
    back.frame=NSMakeRect(500,17,118,40);
    self.hostsSave=[self button:L(@"预览并保存…") action:@selector(previewHosts:)];
    self.hostsSave.frame=NSMakeRect(628,17,174,40);
    self.hostsBaseline=@"";
    self.hostsSave.enabled=self.hostsRestore.enabled=NO;
    [self loadHostsFile];
    [self.window makeFirstResponder:self.hostsEditor];
}
- (void)replaceHostsDraft:(void (^)(void))action {
    if(self.busy || self.window.attachedSheet)return;
    if(![self hostsDirty]){action();return;}
    NSAlert *a=[self confirmation:L(@"放弃 hosts 草稿？") body:L(@"当前未保存的内容将被丢弃。系统 hosts 文件不会改变。")];
    [self confirmConfig:a button:L(@"放弃草稿") action:action];
}
- (void)reloadHosts:(id)sender {
    __weak SwitchPanel *weak=self;
    [self replaceHostsDraft:^{[weak loadHostsFile];}];
}
- (void)restoreHosts:(id)sender {
    NSString *old=readHosts(YES);
    if(!old){[self message:L(@"没有可用备份") detail:L(@"首次成功保存后可以载入上一版。")];return;}
    NSAlert *a=[self confirmation:L(@"载入上一版 hosts？") body:L(@"将替换编辑器里的草稿。预览并确认保存后才会写入系统。")];
    __weak SwitchPanel *weak=self;
    [self confirmConfig:a button:L(@"载入草稿") action:^{
        weak.hostsEditor.string=old;[weak updateHostsState];
    }];
}
- (void)leaveHosts:(id)sender {
    __weak SwitchPanel *weak=self;
    [self replaceHostsDraft:^{
        SwitchPanel *panel=weak;
        [panel swapPage:panel.home size:homeSize()];
        panel.window.title=L(@"网络分流开关");
        panel.hostsEditor.delegate=nil;
        panel.hostsPage=nil;panel.hostsEditor=nil;panel.hostsBaseline=nil;
        [panel refresh:nil];
    }];
}
- (void)flushHosts:(id)sender {
    if(self.busy || self.window.attachedSheet)return;
    NSAlert *a=[self confirmation:L(@"强制刷新 DNS？") body:L(@"清除 macOS 的 DNS 缓存并请求重新检查分流。只使用已保存的 hosts，不会写入草稿、断开网络或弹出共享盘。浏览器自带的缓存可能仍需单独刷新。需要管理员授权。")];
    __weak SwitchPanel *weak=self;
    [self confirmConfig:a button:L(@"刷新 DNS") action:^{[weak performHosts:nil];}];
}
- (void)previewHosts:(id)sender {
    if(self.busy || self.window.attachedSheet || ![self hostsDirty])return;
    NSString *next=[self.hostsEditor.string copy];
    NSString *issue=hostsIssue(next);
    if(issue){[self message:L(@"请检查 hosts") detail:issue];return;}
    if(![self.hostsBaseline isEqual:readHosts(NO)]){
        [self message:L(@"hosts 已变化") detail:L(@"草稿仍保留。请复制需要的内容，重新读取后再编辑。")];return;
    }
    NSAlert *a=[self confirmation:L(@"保存 hosts 并刷新 DNS？") body:L(@"修改会影响这台 Mac 的系统域名解析。请核对下方变更。保存时会备份当前文件、替换 /etc/hosts 并刷新 DNS，需要管理员授权。")];
    NSScrollView *diff=[self makeList:NSMakeRect(0,0,525,200)];
    [(NSTextView *)diff.documentView setString:hostsDiff(self.hostsBaseline,next)];
    a.accessoryView=diff;
    __weak SwitchPanel *weak=self;
    [self confirmConfig:a button:L(@"保存并刷新") action:^{[weak performHosts:next];}];
}
- (void)performHosts:(NSString *)next {
    if(self.busy || !self.hostsPage || (next && ![next isEqual:self.hostsEditor.string]))return;
    NSFileManager *fm=NSFileManager.defaultManager;
    NSURL *folder=nil,*file=nil;
    if(next){
        folder=[fm.temporaryDirectory URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
        file=[folder URLByAppendingPathComponent:@"draft"];
        if(![fm createDirectoryAtURL:folder withIntermediateDirectories:NO attributes:@{NSFilePosixPermissions:@0700} error:nil]){
            [self message:L(@"无法暂存草稿") detail:L(@"没有修改系统文件。")];return;
        }
        if(![[next dataUsingEncoding:NSUTF8StringEncoding] writeToURL:file options:NSDataWritingWithoutOverwriting error:nil]){
            [fm removeItemAtURL:folder error:nil];
            [self message:L(@"无法暂存草稿") detail:L(@"没有修改系统文件。")];return;
        }
    }
    NSString *source=hostsAuthorization(self.hostsBaseline,next,file.path);
    NSDictionary *err=nil;
    self.busy=YES;
    NSAppleEventDescriptor *result=source?[[[NSAppleScript alloc] initWithSource:source] executeAndReturnError:&err]:nil;
    self.busy=NO;
    if(folder)[fm removeItemAtURL:folder error:nil];
    if(!result){
        if([err[NSAppleScriptErrorNumber] integerValue]!=-128)
            [self message:L(@"未能完成操作") detail:helperMessage(err[NSAppleScriptErrorMessage])?:L(@"草稿已保留，请核对文件和授权状态。")];
        return;
    }
    if(next){
        if(![readHosts(NO) isEqual:next]){[self message:L(@"保存后核对失败") detail:L(@"请重新读取系统文件并核对。")];return;}
        self.hostsBaseline=next;self.hostsRestore.enabled=readHosts(YES)!=nil;
    }
    [self updateHostsState];
    NSString *response=result.stringValue;
    if(![response hasPrefix:@"ok "]){
        [self message:next?L(@"已保存，DNS 刷新失败"):L(@"DNS 刷新失败") detail:L(@"可再次点击「强制刷新 DNS」。")];return;
    }
    if([response hasSuffix:@"pending"]){
        [self message:next?L(@"已保存并刷新 DNS"):L(@"已刷新 DNS") detail:L(@"未能立即启动分流检查，后台将在下个检查周期重试。")];return;
    }
    self.hostsStatus.stringValue=next?L(@"已保存并刷新 DNS"):([self hostsDirty]?L(@"已刷新 DNS  ·  草稿未保存"):L(@"已刷新 DNS"));
    self.hostsStatus.textColor=NSColor.systemGreenColor;
}
