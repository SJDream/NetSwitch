@interface IconGridView : NSView
@end
@implementation IconGridView
- (BOOL)isFlipped { return YES; }
@end

@interface GroupIconButton : NSButton
@property (nonatomic) BOOL picked;
@property (nonatomic, copy) NSString *iconKey;
@end

@implementation GroupIconButton
- (void)setPicked:(BOOL)picked {
    _picked = picked;
    self.contentTintColor = picked ? NSColor.controlAccentColor : NSColor.labelColor;
    [self setAccessibilityValue:@(picked)];
    self.needsDisplay = YES;
}
- (void)drawRect:(NSRect)dirtyRect {
    if (self.picked) {
        NSBezierPath *outline = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds, 1, 1)
                                                               xRadius:8 yRadius:8];
        [[NSColor.controlAccentColor colorWithAlphaComponent:0.14] setFill];
        [outline fill];
        [NSColor.controlAccentColor setStroke];
        [outline stroke];
    }
    [super drawRect:dirtyRect];
}
@end

@interface GroupIconPicker : NSView <NSSearchFieldDelegate>
@property (nonatomic) NSInteger tag;
@property (nonatomic, copy, readonly) NSString *selectedIcon;
@property (nonatomic, strong) NSSearchField *search;
@property (nonatomic, strong) NSPopUpButton *category;
@property (nonatomic, strong) NSImageView *preview;
@property (nonatomic, strong) NSTextField *caption, *countLabel, *emptyLabel;
@property (nonatomic, strong) NSScrollView *scroll;
@property (nonatomic, strong) IconGridView *grid;
- (instancetype)initWithFrame:(NSRect)frame selectedIcon:(NSString *)key;
@end

@implementation GroupIconPicker
@synthesize tag = _tag;
- (instancetype)initWithFrame:(NSRect)frame selectedIcon:(NSString *)key {
    self = [super initWithFrame:frame];
    if (!self) return nil;
    [self setAccessibilityElement:YES];
    [self setAccessibilityRole:NSAccessibilityGroupRole];
    [self setAccessibilityLabel:L(@"分组图标")];
    _selectedIcon = [key copy];
    CGFloat width = NSWidth(frame);
    textField(self, NSMakeRect(2, 214, 70, 21), L(@"图标"), 13, NSFontWeightMedium, NSColor.labelColor);
    self.preview = symbol(self, NSMakeRect(86, 215, 20, 20), @"folder", NSColor.controlAccentColor);
    self.caption = textField(self, NSMakeRect(114, 214, 190, 21), @"", 13, NSFontWeightMedium, NSColor.labelColor);
    self.countLabel = textField(self, NSMakeRect(width-124, 214, 120, 20), @"", 12, NSFontWeightRegular, NSColor.secondaryLabelColor);
    self.countLabel.alignment = NSTextAlignmentRight;
    self.category = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(-3, 175, 161, 32) pullsDown:NO];
    [self.category addItemWithTitle:L(@"全部分类")];
    NSOrderedSet *categories = [NSOrderedSet orderedSetWithArray:[groupIconCatalog() valueForKey:@"category"]];
    for (NSString *category in categories) [self.category addItemWithTitle:L(category)];
    self.category.target = self;
    self.category.action = @selector(filterIcons:);
    [self.category setAccessibilityLabel:L(@"图标分类")];
    [self addSubview:self.category];

    self.search = [[NSSearchField alloc] initWithFrame:NSMakeRect(163, 178, width-165, 27)];
    self.search.placeholderString = L(@"搜索图标，如「服务器」或 Wi-Fi");
    self.search.delegate = self;
    self.search.target = self;
    self.search.action = @selector(filterIcons:);
    [self.search setAccessibilityLabel:L(@"搜索图标")];
    [self addSubview:self.search];

    self.scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, width, 166)];
    self.scroll.borderType = NSBezelBorder;
    self.scroll.hasVerticalScroller = YES;
    self.scroll.autohidesScrollers = YES;
    self.scroll.verticalLineScroll = 40;
    self.grid = [[IconGridView alloc] initWithFrame:self.scroll.contentView.bounds];
    self.scroll.documentView = self.grid;
    [self addSubview:self.scroll];
    self.emptyLabel = textField(self, NSMakeRect(6, 72, width-12, 22), L(@"没有匹配的图标，请更换关键词或分类"),
                                13, NSFontWeightRegular, NSColor.secondaryLabelColor);
    self.emptyLabel.alignment = NSTextAlignmentCenter;
    [self setAccessibilityChildren:@[self.caption, self.countLabel, self.category, self.search,
                                     self.scroll, self.emptyLabel]];
    [self showSelection];
    [self reloadGridRevealingSelection:YES];
    return self;
}

- (void)showSelection {
    NSUInteger index = [groupIcons() indexOfObject:self.selectedIcon];
    if (index == NSNotFound) return;
    self.caption.stringValue = L(groupIconCatalog()[index][@"title"]);
    self.preview.image = groupIconImage(self.selectedIcon);
}

- (void)selectIcon:(GroupIconButton *)sender {
    _selectedIcon = sender.iconKey;
    for (GroupIconButton *button in self.grid.subviews) button.picked = button == sender;
    [self showSelection];
}

- (void)filterIcons:(id)sender {
    [self reloadGridRevealingSelection:NO];
}
- (void)controlTextDidChange:(NSNotification *)note {
    [self filterIcons:note.object];
}
- (BOOL)control:(NSControl *)control textView:(NSTextView *)view doCommandBySelector:(SEL)command {
    if (command != @selector(insertNewline:)) return NO;
    GroupIconButton *first = self.grid.subviews.firstObject;
    if (first) [self selectIcon:first];
    return YES;
}

- (void)reloadGridRevealingSelection:(BOOL)reveal {
    NSString *category = self.category.indexOfSelectedItem ? self.category.titleOfSelectedItem : nil;
    NSCharacterSet *separators = [NSCharacterSet characterSetWithCharactersInString:@" -._"];
    NSString *query = [[self.search.stringValue componentsSeparatedByCharactersInSet:separators] componentsJoinedByString:@""];
    NSMutableArray *buttons = [NSMutableArray array];
    NSView *selected = nil;
    const NSInteger columns = 10;
    CGFloat cellWidth = floor((self.scroll.contentSize.width - 16) / columns);
    for (NSDictionary *entry in groupIconCatalog()) {
        if (category && ![category isEqual:L(entry[@"category"])]) continue;
        if (query.length) {
            NSString *terms = [@[L(entry[@"title"]),L(entry[@"category"]),entry[@"title"],entry[@"keywords"],entry[@"category"]] componentsJoinedByString:@" "];
            NSString *normalized = [[terms componentsSeparatedByCharactersInSet:separators] componentsJoinedByString:@""];
            if (![normalized localizedCaseInsensitiveContainsString:query]) continue;
        }
        NSInteger n = buttons.count;
        GroupIconButton *button = [[GroupIconButton alloc] initWithFrame:
            NSMakeRect(8 + (n % columns)*cellWidth, 3 + (n / columns)*40, cellWidth-2, 37)];
        button.iconKey = entry[@"id"];
        button.bordered = NO;
        button.imagePosition = NSImageOnly;
        button.image = groupIconImage(entry[@"id"]);
        button.toolTip = L(entry[@"title"]);
        [button setAccessibilityLabel:L(entry[@"title"])];
        button.target = self;
        button.action = @selector(selectIcon:);
        button.picked = [entry[@"id"] isEqual:self.selectedIcon];
        if (button.picked) selected = button;
        [buttons addObject:button];
    }
    NSUInteger rows = (buttons.count + columns - 1) / columns;
    self.grid.frame = NSMakeRect(0, 0, self.scroll.contentSize.width, MAX(self.scroll.contentSize.height, rows * 40 + 4));
    self.grid.subviews = buttons;
    self.countLabel.stringValue = [NSString stringWithFormat:L(@"%lu 个图标"), (unsigned long)buttons.count];
    self.emptyLabel.hidden = buttons.count > 0;
    [self.grid scrollPoint:NSZeroPoint];
    if (reveal && selected) [self.grid scrollRectToVisible:NSInsetRect(selected.frame, 0, -2)];
}
@end
