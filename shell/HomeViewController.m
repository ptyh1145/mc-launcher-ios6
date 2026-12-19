/* HomeViewController - iOS 6.1 compatible, programmatic frames only.
 * Layout: pack list, profile name, memory (user-adjustable), JVM args, launch button. */
#import "HomeViewController.h"
#import "miniunzip.h"

#define CFG_ROOT  "/var/mobile/Library/mclauncher/config"
#define PACKS_ROOT "/var/mobile/Library/mclauncher/packs"

extern int launchJVM(int argc, char *argv[]);

static NSString *CfgPath(NSString *file) {
    return [NSString stringWithFormat:@"%@/%@", @CFG_ROOT, file];
}

static NSString *ReadCfg(NSString *file) {
    return [NSString stringWithContentsOfFile:CfgPath(file)
                                     encoding:NSUTF8StringEncoding error:NULL];
}

static void WriteCfg(NSString *file, NSString *text) {
    [[NSFileManager defaultManager] createFileAtPath:CfgPath(file)
                                            contents:[text dataUsingEncoding:NSUTF8StringEncoding]
                                          attributes:NULL];
}

@implementation HomeViewController {
    UITableView      *_packList;
    NSMutableArray   *_packs;
    UITextField      *_nameField;
    UISlider         *_memSlider;
    UILabel          *_memLabel;
    UITextField      *_jvmField;
    UIButton         *_launchButton;
    UITextView       *_logView;
    BOOL             _running;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    // layout in viewDidLoad: bounds are final here (loadView runs too early)
    CGFloat W = self.view.bounds.size.width;
    CGFloat H = self.view.bounds.size.height;
    self.view.backgroundColor = [UIColor colorWithRed:0.11 green:0.11 blue:0.12 alpha:1.0];

    UILabel *title = [[UILabel alloc] initWithFrame:CGRectMake(0, 12, W, 24)];
    title.text = @"MC Launcher";
    title.textColor = [UIColor whiteColor];
    title.backgroundColor = [UIColor clearColor];
    title.opaque = NO;
    title.font = [UIFont boldSystemFontOfSize:19];
    title.textAlignment = NSTextAlignmentCenter;
    [self.view addSubview:title];

    [self addSectionLabel:@"Data Packs" y:44];
    _packList = [[UITableView alloc] initWithFrame:CGRectMake(12, 66, W - 24, 104)
                                             style:UITableViewStylePlain];
    _packList.dataSource = self;
    _packList.delegate = self;
    _packList.backgroundColor = [UIColor colorWithRed:0.16 green:0.16 blue:0.18 alpha:1.0];
    [self.view addSubview:_packList];
    [self scanPacks];

    [self addSectionLabel:@"Nickname" y:178];
    _nameField = [self makeField:CGRectMake(12, 200, W - 24, 34) placeholder:@"Player"];
    _nameField.text = ReadCfg(@"username.txt") ?: @"";
    [self.view addSubview:_nameField];

    [self addSectionLabel:@"Memory (MB)" y:242];
    int saved = [ReadCfg(@"mem-mb.txt") intValue];
    if (saved < 32) saved = 112;
    _memSlider = [[UISlider alloc] initWithFrame:CGRectMake(12, 268, W - 130, 28)];
    _memSlider.minimumValue = 32; _memSlider.maximumValue = 512;
    _memSlider.value = saved;
    [_memSlider addTarget:self action:@selector(memChanged:)
         forControlEvents:UIControlEventValueChanged];
    [self.view addSubview:_memSlider];
    _memLabel = [[UILabel alloc] initWithFrame:CGRectMake(W - 112, 268, 100, 28)];
    _memLabel.textColor = [UIColor whiteColor];
    _memLabel.backgroundColor = [UIColor clearColor];
    _memLabel.opaque = NO;
    _memLabel.textAlignment = NSTextAlignmentRight;
    _memLabel.text = [NSString stringWithFormat:@"%d MB", saved];
    [self.view addSubview:_memLabel];

    [self addSectionLabel:@"JVM args (one per line)" y:304];
    _jvmField = [[UITextField alloc] initWithFrame:CGRectMake(12, 326, W - 24, 56)];
    _jvmField.backgroundColor = [UIColor colorWithRed:0.16 green:0.16 blue:0.18 alpha:1.0];
    _jvmField.textColor = [UIColor whiteColor];
    _jvmField.font = [UIFont systemFontOfSize:13];
    _jvmField.delegate = self;
    _jvmField.text = ReadCfg(@"jvm-args.txt") ?: @"";
    [self.view addSubview:_jvmField];

    _launchButton = [UIButton buttonWithType:UIButtonTypeRoundedRect];
    _launchButton.frame = CGRectMake(12, 394, W - 24, 40);
    _launchButton.backgroundColor = [UIColor colorWithRed:0.20 green:0.45 blue:0.22 alpha:1.0];
    _launchButton.titleLabel.font = [UIFont boldSystemFontOfSize:17];
    [_launchButton setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    [self setLaunchTitle:@"Launch" enabled:YES];
    [_launchButton addTarget:self action:@selector(launchTapped)
            forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:_launchButton];

    _logView = [[UITextView alloc] initWithFrame:CGRectMake(12, 444, W - 24, H - 456)];
    _logView.editable = NO;
    _logView.font = [UIFont systemFontOfSize:11];
    _logView.backgroundColor = [UIColor colorWithRed:0.07 green:0.07 blue:0.08 alpha:1.0];
    _logView.textColor = [UIColor colorWithRed:0.75 green:0.85 blue:0.75 alpha:1.0];
    [self.view addSubview:_logView];
    [self appendLog:@"Ready. Drop a pack.zip into /var/mobile/DataPacks - it is imported automatically."];
    [self importPendingZips];
}

/* In-app instance import: any /var/mobile/DataPacks/*.zip that has no matching
 * directory under PACKS_ROOT is unpacked there (no iFile / no unzip binary). */
- (void)importPendingZips {
    static NSString *const SRC = @"/var/mobile/DataPacks";
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray *entries = [fm contentsOfDirectoryAtPath:SRC error:NULL];
    if (!entries || ![entries count]) return;

    int imported = 0;
    for (NSString *name in entries) {
        if (![name hasSuffix:@".zip"]) continue;
        NSString *stem = [name substringToIndex:[name length] - 4];
        if (![stem length]) continue;
        NSString *src = [NSString stringWithFormat:@"%@/%@", SRC, name];
        NSString *target = [NSString stringWithFormat:@"%@/%@", @PACKS_ROOT, stem];

        /* Re-import when the zip is newer than the installed pack, otherwise a
         * rebuilt pack (new liblwjgl / new jar) would silently never arrive. */
        NSDictionary *sa = [fm attributesOfItemAtPath:src error:NULL];
        NSDictionary *ta = [fm attributesOfItemAtPath:target error:NULL];
        if (ta && [sa fileModificationDate] > [ta fileModificationDate]) {
            [fm removeItemAtPath:target error:NULL];
            [self appendLog:[NSString stringWithFormat:@"Updating pack '%@' (zip is newer)", stem]];
        } else if ([fm fileExistsAtPath:target]) {
            continue;
        }

        [fm createDirectoryAtPath:target withIntermediateDirectories:YES attributes:NULL error:NULL];
        char err[256]; err[0] = '\0';
        int rc = miniunzip_extract([src UTF8String], [target UTF8String], err, sizeof(err));
        if (rc == 0) {
            /* keep the extracted tree older than nothing: mtime now, so a later
             * drop of the same zip still wins by being newer */
            [fm setAttributes:@{NSFileModificationDate: [NSDate date]} ofItemAtPath:target error:NULL];
            [self appendLog:[NSString stringWithFormat:@"Imported pack '%@'", stem]];
            imported++;
        } else {
            [self appendLog:[NSString stringWithFormat:@"Import '%@' failed (rc=%d): %s", stem, rc, err]];
            [fm removeItemAtPath:target error:NULL];
        }
    }
    if (imported) [self scanPacks];
}

- (void)addSectionLabel:(NSString *)text y:(CGFloat)y {
    UILabel *l = [[UILabel alloc] initWithFrame:CGRectMake(12, y, self.view.bounds.size.width - 24, 16)];
    l.text = text;
    l.font = [UIFont systemFontOfSize:12];
    l.textColor = [UIColor colorWithWhite:0.68 alpha:1.0];
    l.backgroundColor = [UIColor clearColor];
    l.opaque = NO;
    [self.view addSubview:l];
}

- (UITextField *)makeField:(CGRect)f placeholder:(NSString *)ph {
    UITextField *t = [[UITextField alloc] initWithFrame:f];
    t.backgroundColor = [UIColor colorWithRed:0.16 green:0.16 blue:0.18 alpha:1.0];
    t.textColor = [UIColor whiteColor];
    t.placeholder = ph;
    t.borderStyle = UITextBorderStyleRoundedRect;
    t.delegate = self;
    return t;
}

- (void)scanPacks {
    [_packs removeAllObjects];
    _packs = [[NSMutableArray alloc] init];
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray *entries = [fm contentsOfDirectoryAtPath:@PACKS_ROOT error:NULL];
    NSString *selected = ReadCfg(@"selected-pack.txt");
    for (NSString *e in entries) {
        NSString *p = [NSString stringWithFormat:@"%@/%@", @PACKS_ROOT, e];
        if ([fm fileExistsAtPath:[p stringByAppendingPathComponent:@"pack.json"]] ||
            [fm fileExistsAtPath:[p stringByAppendingPathComponent:@"mc"]]) {
            [_packs addObject:e];
        }
    }
    if (selected && [_packs containsObject:selected]) {
        NSUInteger idx = [_packs indexOfObject:selected];
        dispatch_async(dispatch_get_main_queue(), ^{
            NSIndexPath *ip = [NSIndexPath indexPathForRow:idx inSection:0];
            [_packList selectRowAtIndexPath:ip animated:NO scrollPosition:UITableViewScrollPositionNone];
        });
    }
    [_packList reloadData];
}

- (void)memChanged:(UISlider *)s {
    int v = (int)(s.value + 0.5f);
    _memLabel.text = [NSString stringWithFormat:@"%d MB", v];
    WriteCfg(@"mem-mb.txt", [NSString stringWithFormat:@"%d", v]);
}

- (void)launchTapped {
    if (_running) return;
    [self.view endEditing:YES];
    WriteCfg(@"username.txt", _nameField.text);
    WriteCfg(@"jvm-args.txt", _jvmField.text);
    NSString *sel = ReadCfg(@"selected-pack.txt");
    if (!sel || sel.length == 0) {
        [self appendLog:@"Select a data pack first"];
        return;
    }
    _running = YES;
    [self setLaunchTitle:@"Launching..." enabled:NO];
    [self appendLog:@"Starting JVM..."];
    NSString *name = sel;
    int mem = (int)(_memSlider.value + 0.5f);
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        setenv("MCL6_PACK_NAME", [name UTF8String], 1);
        char membuf[32]; snprintf(membuf, sizeof(membuf), "%d", mem);
        setenv("MCL6_MEM_MB", membuf, 1);
        int rc = launchJVM(0, NULL);
        dispatch_async(dispatch_get_main_queue(), ^{
            _running = NO;
            [self setLaunchTitle:@"Launch" enabled:YES];
            [self appendLog:[NSString stringWithFormat:@"JVM exited, rc=%d (log: /var/mobile/Library/mclauncher/latestlog.txt)", rc]];
        });
    });
}

- (void)setLaunchTitle:(NSString *)t enabled:(BOOL)en {
    [_launchButton setTitle:t forState:UIControlStateNormal];
    _launchButton.enabled = en;
    _launchButton.backgroundColor = en
        ? [UIColor colorWithRed:0.20 green:0.45 blue:0.22 alpha:1.0]
        : [UIColor colorWithRed:0.30 green:0.30 blue:0.30 alpha:1.0];
}

- (void)appendLog:(NSString *)line {
    NSString *cur = _logView.text ?: @"";
    _logView.text = [NSString stringWithFormat:@"%@%@\n", cur, line];
}

/* ---- table ---- */
- (NSInteger)tableView:(UITableView *)tv numberOfRowsInSection:(NSInteger)sec { return _packs.count; }
- (UITableViewCell *)tableView:(UITableView *)tv cellForRowAtIndexPath:(NSIndexPath *)ip {
    static NSString *id_ = @"p";
    UITableViewCell *c = [tv dequeueReusableCellWithIdentifier:id_];
    if (!c) c = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:id_];
    c.textLabel.text = _packs[ip.row];
    c.textLabel.textColor = [UIColor whiteColor];
    c.backgroundColor = [UIColor clearColor];
    return c;
}
- (void)tableView:(UITableView *)tv didSelectRowAtIndexPath:(NSIndexPath *)ip {
    NSString *name = _packs[ip.row];
    WriteCfg(@"selected-pack.txt", name);
    [self appendLog:[NSString stringWithFormat:@"Selected pack: %@", name]];
    [self importPendingZips];
}

- (BOOL)textFieldShouldReturn:(UITextField *)f { [f resignFirstResponder]; return YES; }

@end
