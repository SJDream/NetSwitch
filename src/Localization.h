// Only localize presentation strings. Rule names, SSIDs and hostnames are data.
static NSString *const languagePreference = @"NetSwitchDisplayLanguage";
static NSArray<NSString *> *languageChoices(void) {
    return @[@"system", @"zh-Hans", @"zh-Hant", @"en"];
}

static NSString *preferredLanguage(NSArray<NSString *> *languages) {
    for (NSString *tag in languages) {
        NSLocale *locale = [NSLocale localeWithLocaleIdentifier:tag];
        if ([locale.languageCode isEqual:@"en"]) return @"en";
        if (![locale.languageCode isEqual:@"zh"]) continue;
        if (locale.scriptCode) return [locale.scriptCode isEqual:@"Hant"] ? @"zh-Hant" : @"zh-Hans";
        return [@[@"TW", @"HK", @"MO"] containsObject:locale.countryCode ?: @""] ? @"zh-Hant" : @"zh-Hans";
    }
    return @"zh-Hans";
}

static NSString *languageChoice;
static NSBundle *translationBundle;

static void selectLanguage(NSString *choice) {
    languageChoice = choice && [languageChoices() containsObject:choice] ? choice : @"system";
    NSString *language = [languageChoice isEqual:@"system"] ? preferredLanguage(NSLocale.preferredLanguages) : languageChoice;
#ifdef NETSWITCH_TEST_FIXTURE
    NSString *root = [NSFileManager.defaultManager.currentDirectoryPath stringByAppendingPathComponent:@"resources"];
#else
    NSString *root = NSBundle.mainBundle.resourcePath;
#endif
    NSString *path = [root stringByAppendingPathComponent:[language stringByAppendingPathExtension:@"lproj"]];
    translationBundle = [language isEqual:@"zh-Hans"] ? nil : [NSBundle bundleWithPath:path];
}

static NSString *L(NSString *key) NS_FORMAT_ARGUMENT(1);
static NSString *L(NSString *key) {
    return translationBundle && key ? [translationBundle localizedStringForKey:key value:key table:nil] : key;
}

// Translate only known helper diagnostics, keeping system errors and paths intact.
static NSString *helperMessage(NSString *message) {
    if (!translationBundle || !message.length) return message;
    NSMutableArray *lines = [NSMutableArray array];
    for (NSString *line in [message componentsSeparatedByString:@"\n"]) {
        NSString *key = [line stringByReplacingOccurrencesOfString:@"sampleuser" withString:@"{account}"];
        key = [key stringByReplacingOccurrencesOfString:@"workfiles" withString:@"{share}"];
        NSString *translated = L(key);
        if ([translated isEqual:key]) translated = line;
        for (NSString *prefix in @[@"请核对后台恢复文件 ", @"请检查后台恢复文件 "]) {
            if ([line hasPrefix:prefix]) translated = [L(prefix) stringByAppendingString:[line substringFromIndex:prefix.length]];
        }
        [lines addObject:translated];
    }
    return [lines componentsJoinedByString:@"\n"];
}
