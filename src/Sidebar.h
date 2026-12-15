// The navigation list contains references into the original text views.
// Searching never replaces a page with a filtered copy of its rules.
- (void)buildSidebar {
    self.activeGroup=0;
    NSBox *box=[[NSBox alloc] initWithFrame:NSMakeRect(18,80,272,384)];
    box.boxType=NSBoxCustom;
    box.titlePosition=NSNoTitle;
    box.contentViewMargins=NSZeroSize;
    box.cornerRadius=13;
    box.borderWidth=0.7;
    box.borderColor=NSColor.separatorColor;
    box.fillColor=[NSColor.controlBackgroundColor colorWithAlphaComponent:0.64];
    [self.config addSubview:box];
    NSView *nav=box.contentView;
    self.search=[[NSSearchField alloc] initWithFrame:NSMakeRect(10,339,250,32)];
    self.search.placeholderString=L(@"搜索分组、域名或 IP");
    self.search.toolTip=L(@"跨分组查找（⌘F），按回车定位首条结果");
    self.search.controlSize=NSControlSizeLarge;
    self.search.delegate=self;
    self.search.target=self;
    self.search.action=@selector(updateSearch:);
    self.search.sendsWholeSearchString=YES;
    [nav addSubview:self.search];
    self.sectionTitle=textField(nav,NSMakeRect(15,304,242,21),L(@"配置分组"),12,NSFontWeightSemibold,NSColor.secondaryLabelColor);
    NSScrollView *list=[[NSScrollView alloc] initWithFrame:NSMakeRect(5,48,260,254)];
    list.hasVerticalScroller=YES;
    list.autohidesScrollers=YES;
    list.drawsBackground=NO;
    list.borderType=NSNoBorder;
    [nav addSubview:list];
    self.sidebar=[[NSTableView alloc] initWithFrame:list.bounds];
    self.sidebar.headerView=nil;
    self.sidebar.style=NSTableViewStyleFullWidth;
    self.sidebar.backgroundColor=NSColor.clearColor;
    self.sidebar.allowsMultipleSelection=NO;
    self.sidebar.allowsEmptySelection=YES;
    self.sidebar.allowsColumnReordering=NO;
    self.sidebar.rowHeight=32;
    self.sidebar.intercellSpacing=NSMakeSize(0,3);
    self.sidebar.columnAutoresizingStyle=NSTableViewLastColumnOnlyAutoresizingStyle;
    NSTableColumn *col=[[NSTableColumn alloc] initWithIdentifier:@"group"];
    col.width=260;
    col.editable=NO;
    col.resizingMask=NSTableColumnAutoresizingMask;
    [self.sidebar addTableColumn:col];
    self.sidebar.delegate=self;
    self.sidebar.dataSource=self;
    self.sidebar.target=self;
    self.sidebar.action=@selector(clickNavigation:);
    [self.sidebar setAccessibilityLabel:L(@"配置分组和匹配的规则")];
    self.sidebar.menu=[[NSMenu alloc] initWithTitle:L(@"分组操作")];
    self.sidebar.menu.delegate=self;
    self.sidebar.menu.autoenablesItems=NO;
    [self.sidebar registerForDraggedTypes:@[@"local.netswitch.group"]];
    [self.sidebar setDraggingSourceOperationMask:NSDragOperationMove forLocal:YES];
    list.documentView=self.sidebar;
    self.addGroupButton=[NSButton buttonWithTitle:L(@"新建分组") image:[NSImage imageWithSystemSymbolName:@"plus" accessibilityDescription:nil] target:self action:@selector(newGroup:)];
    self.addGroupButton.frame=NSMakeRect(6,7,120,33);
    self.addGroupButton.bezelStyle=NSBezelStyleRounded;
    [nav addSubview:self.addGroupButton];
    self.settingsButton=[NSButton buttonWithTitle:L(@"网络与频率") target:self action:@selector(openNetworkSettings:)];
    self.settingsButton.frame=NSMakeRect(128,7,136,33);
    self.settingsButton.bezelStyle=NSBezelStyleRounded;
    [nav addSubview:self.settingsButton];
    self.emptySearch=textField(nav,NSMakeRect(6,218,258,50),L(@"没有匹配项\n试试分组名、域名或 IP"),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    self.emptySearch.usesSingleLineMode=NO;
    self.emptySearch.maximumNumberOfLines=2;
    self.emptySearch.lineBreakMode=NSLineBreakByWordWrapping;
    self.emptySearch.alignment=NSTextAlignmentCenter;
    self.emptySearch.hidden=YES;
}
- (void)openNetworkSettings:(id)sender {
    self.search.stringValue=@"";
    self.activeGroup=self.groups.count;
    [self selectGroup:nil];
}
- (NSInteger)numberOfRowsInTableView:(NSTableView *)table { return self.navRows.count; }
- (NSTableRowView *)tableView:(NSTableView *)table rowViewForRow:(NSInteger)row {
    GroupRow *v=[table makeViewWithIdentifier:@"navigationRow" owner:self];
    if(!v){ v=[GroupRow new]; v.identifier=@"navigationRow"; }
    return v;
}
- (NSView *)tableView:(NSTableView *)table viewForTableColumn:(NSTableColumn *)column row:(NSInteger)row {
    NSDictionary *item=self.navRows[row];
    if(item[@"heading"]) {
        NSView *rowView=[[NSView alloc] initWithFrame:NSMakeRect(0,0,column.width,32)];
        textField(rowView,NSMakeRect(10,6,column.width-18,20),item[@"heading"],12,NSFontWeightSemibold,NSColor.secondaryLabelColor);
        return rowView;
    }
    BOOL isHost=item[@"range"]!=nil;
    BOOL off=[item[@"off"] boolValue];
    NSString *identifier=isHost?@"host":(off?@"paused":@"section");
    NSTableCellView *cell=[table makeViewWithIdentifier:identifier owner:self];
    if(!cell) {
        cell=[[NSTableCellView alloc] initWithFrame:NSMakeRect(0,0,column.width,32)];
        cell.identifier=identifier;
        if(!isHost) cell.imageView=symbol(cell,NSMakeRect(10,7,19,18),@"globe",NSColor.controlAccentColor);
        CGFloat x=isHost?22:36;
        cell.textField=textField(cell,NSMakeRect(x,5,column.width-x-(off?52:6),21),@"",isHost?12:14,isHost?NSFontWeightRegular:NSFontWeightMedium,NSColor.labelColor);
        cell.textField.autoresizingMask=NSViewWidthSizable;
        cell.textField.lineBreakMode=NSLineBreakByTruncatingMiddle;
        if(off){
            NSTextField *status=textField(cell,NSMakeRect(column.width-49,6,44,20),L(@"已停用"),11,NSFontWeightRegular,NSColor.secondaryLabelColor);
            status.autoresizingMask=NSViewMinXMargin;
        }
    }
    if(!isHost) {
        NSString *icon=item[@"icon"];
        cell.imageView.contentTintColor=[item[@"off"] boolValue]?NSColor.tertiaryLabelColor:NSColor.controlAccentColor;
        cell.imageView.image = groupIconImage(icon);
    }
    cell.textField.textColor=[item[@"off"] boolValue]?NSColor.secondaryLabelColor:NSColor.labelColor;
    cell.textField.stringValue=item[@"label"];
    cell.toolTip=off?[item[@"label"] stringByAppendingString:L(@" · 已停用")]:item[@"label"];
    return cell;
}
- (NSString *)query {
    return [self.search.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}
- (void)updateSidebar {
    if (!self.config || self.pages.count!=self.groups.count) return;
    NSString *query=[self query];
    NSString *target=ipRule(query);
    NSMutableArray *rows=[NSMutableArray array];
    BOOL sections=!query.length && self.groups.count>4;
    self.sectionTitle.hidden=sections;
    self.sidebar.enclosingScrollView.frame=NSMakeRect(5,48,260,sections?282:254);
    self.settingsButton.contentTintColor=self.activeGroup==(NSInteger)self.groups.count?NSColor.controlAccentColor:nil;
    NSInteger selected=-1, totalMatches=0;
    for(NSInteger i=0;i<=(NSInteger)self.pages.count;i++) {
        BOOL settings=i==(NSInteger)self.pages.count;
        NSString *name=settings?L(@"网络与频率"):displayGroupName(self.groups[i]);
        if(sections && (i==0 || i==4))
            [rows addObject:@{@"heading":i==0?L(@"系统分组"):(self.editing?L(@"自定义分组  ·  可拖动排序"):L(@"自定义分组"))}];
        NSMutableArray *hits=[NSMutableArray array];
        __block NSUInteger count=0;
        if(!settings) {
            NSTextView *editor=self.pages[i].documentView;
            [editor.string enumerateSubstringsInRange:NSMakeRange(0,editor.string.length) options:NSStringEnumerationByLines usingBlock:^(NSString *line,NSRange range,NSRange enclosing,BOOL *stop) {
                (void)enclosing; (void)stop;
                NSString *trim=[line stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
                if(!trim.length) return;
                count++;
                if(query.length && ([trim localizedCaseInsensitiveContainsString:query] ||
                                    (target && ipContains(ipRule(trim),target)))) {
                    [hits addObject:@{@"label":trim,@"group":@(i),@"range":[NSValue valueWithRange:range]}];
                } else if(query.length && [trim hasPrefix:@"*."]) {
                    for(NSString *host in self.ruleSource[@"matches"][self.groups[i][@"id"]][trim.lowercaseString])
                        if([host localizedCaseInsensitiveContainsString:query])
                            [hits addObject:@{@"label":host,@"group":@(i),@"range":[NSValue valueWithRange:range]}];
                }
            }];
        }
        NSString *label=settings?name:[NSString stringWithFormat:L(@"%@(%lu)"),name,(unsigned long)count];
        BOOL off=!settings && ![self.groups[i][@"enabled"] boolValue];
        if(i==self.activeGroup){self.groupTitle.stringValue=label;self.groupTitle.toolTip=label;}
        if(settings && !query.length)continue;
        if(query.length && !hits.count && ![name localizedCaseInsensitiveContainsString:query])continue;
        if(i==self.activeGroup)selected=rows.count;
        [rows addObject:@{@"group":@(i),@"label":label,@"icon":settings?@"slider.horizontal.3":self.groups[i][@"icon"],@"off":@(off)}];
        [rows addObjectsFromArray:hits]; totalMatches+=hits.count;
    }
    self.sectionTitle.stringValue=!query.length?L(@"配置分组"):totalMatches?[NSString stringWithFormat:L(@"匹配 %ld 条规则"),(long)totalMatches]:L(@"搜索结果");
    self.emptySearch.hidden=rows.count!=0;
    if([rows isEqual:self.navRows] && self.sidebar.selectedRow>=0 && [rows[self.sidebar.selectedRow][@"group"] integerValue]==self.activeGroup) return;
    self.updatingSidebar=YES;
    self.navRows=rows;
    [self.sidebar reloadData];
    if(selected>=0) [self.sidebar selectRowIndexes:[NSIndexSet indexSetWithIndex:selected] byExtendingSelection:NO];
    else [self.sidebar deselectAll:nil];
    if(!query.length && selected>=0) [self.sidebar scrollRowToVisible:selected];
    self.updatingSidebar=NO;
}
- (void)goToRow:(NSInteger)row {
    if(row<0 || (NSUInteger)row>=self.navRows.count || self.updatingSidebar)return;
    NSDictionary *item=self.navRows[row];
    if(!item[@"group"])return;
    self.activeGroup=[item[@"group"] integerValue];
    [self selectGroup:self.sidebar];
    if (item[@"range"]) {
        NSTextView *view=self.pages[self.activeGroup].documentView;
        NSRange range=[item[@"range"] rangeValue];
        if(NSMaxRange(range)>view.string.length) return;
        [self.window makeFirstResponder:view];
        [view setSelectedRange:range];
        [view scrollRangeToVisible:range];
    }
}
- (BOOL)tableView:(NSTableView *)table shouldSelectRow:(NSInteger)row {
    return self.navRows[row][@"group"]!=nil;
}
- (void)tableViewSelectionDidChange:(NSNotification *)notification {
    if(notification.object==self.sidebar && !self.updatingSidebar) [self goToRow:self.sidebar.selectedRow];
}
- (void)clickNavigation:(id)sender {
    if(self.sidebar.clickedRow>=0) [self goToRow:self.sidebar.clickedRow];
}
- (void)updateSearch:(id)sender { [self updateSidebar]; }
- (BOOL)control:(NSControl *)control textView:(NSTextView *)view doCommandBySelector:(SEL)command {
    if(control!=self.search)return NO;
    if(command==@selector(insertNewline:)){ [self searchAction:self.search]; return YES; }
    if(command==@selector(cancelOperation:)){
        self.search.stringValue=@"";
        [self updateSidebar];
        return YES;
    }
    return NO;
}
- (void)focusSearch:(id)sender {
    if(!self.config || self.window.attachedSheet) return;
    [self.window makeFirstResponder:self.search];
    [self.search selectText:nil];
}
- (void)controlTextDidChange:(NSNotification *)note {
    if([self.checkFields containsObject:note.object]) { [self selectGroup:nil]; return; }
    if(note.object!=self.search) return;
    [self updateSidebar];
    if(self.navRows.count) [self.sidebar scrollRowToVisible:0];
}
- (void)searchAction:(id)sender {
    [self updateSidebar];
    if(!self.query.length || !self.navRows.count) return;
    NSInteger row=0;
    for(NSDictionary *item in self.navRows) {
        if(item[@"range"]) { row=[self.navRows indexOfObjectIdenticalTo:item];break; }
    }
    [self.sidebar scrollRowToVisible:row];
    if(self.sidebar.selectedRow==row)[self goToRow:row];
    else [self.sidebar selectRowIndexes:[NSIndexSet indexSetWithIndex:row] byExtendingSelection:NO];
}
