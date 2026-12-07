// Existing configurations store SF Symbol names. Lucide uses its own namespace
// with dots to fit the same on-disk and privileged-reader validation rules.
static NSArray<NSDictionary *> *groupIconCatalog(void) {
    static NSArray *catalog;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSArray *symbols = @[@"folder", @"building.2", @"briefcase", @"hammer",
                             @"cloud", @"laptopcomputer", @"play.rectangle", @"star",
                             @"globe", @"square.on.square", @"sparkles", @"arrow.triangle.branch"];
        NSArray *titles = @[@"文件夹", @"办公楼", @"公文包", @"开发工具", @"云服务", @"电脑",
                            @"视频", @"收藏", @"网站", @"协作", @"智能工具", @"分支"];
        NSMutableArray *entries = [NSMutableArray array];
        for (NSUInteger i = 0; i < symbols.count; i++) {
            [entries addObject:@{@"id":symbols[i], @"title":titles[i],
                                  @"category":@"常用图标", @"keywords":symbols[i]}];
        }
#ifdef NETSWITCH_TEST_FIXTURE
        NSString *path = @"resources/Lucide/icons.json";
#else
        NSString *path = [NSBundle.mainBundle pathForResource:@"icons" ofType:@"json" inDirectory:@"Lucide"];
#endif
        NSData *data = path ? [NSData dataWithContentsOfFile:path] : nil;
        NSArray *extra = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
        if ([extra isKindOfClass:NSArray.class]) [entries addObjectsFromArray:extra];
        catalog = [entries copy];
    });
    return catalog;
}

static NSArray<NSString *> *groupIcons(void) {
    static NSArray *keys;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ keys = [groupIconCatalog() valueForKey:@"id"]; });
    return keys;
}

static NSImage *groupIconImage(NSString *key) {
    if (![key hasPrefix:@"lucide."]) {
        return [NSImage imageWithSystemSymbolName:key accessibilityDescription:nil];
    }
    static NSCache *images;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ images = [NSCache new]; });
    NSImage *image = [images objectForKey:key];
    if (image) return image;

    NSUInteger index = [groupIcons() indexOfObject:key];
    if (index == NSNotFound) return nil;
    NSString *svg = groupIconCatalog()[index][@"svg"];
    image = [[NSImage alloc] initWithData:[svg dataUsingEncoding:NSUTF8StringEncoding]];
    if (image) {
        image.template = YES;
        image.size = NSMakeSize(20, 20);
        [images setObject:image forKey:key];
    }
    return image;
}
