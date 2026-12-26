/*
 * window_macos.m — Native macOS embedded WKWebView browser window for Uranium CLI.
 * Opens Uranium's own Cocoa NSWindow with toolbar + live WKWebView.
 * NEVER invokes Safari, Chrome, or `open`.
 */
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include "window.h"

@interface UraniumWindowController : NSObject <NSApplicationDelegate, NSWindowDelegate, WKNavigationDelegate, WKUIDelegate, NSTextFieldDelegate>
@property (strong) NSWindow *window;
@property (strong) WKWebView *webView;
@property (strong) NSTextField *urlField;
@property (strong) NSButton *backBtn;
@property (strong) NSButton *forwardBtn;
@property (strong) NSButton *reloadBtn;
@property (strong) NSButton *goBtn;
@property (strong) NSProgressIndicator *spinner;
@property (copy) NSString *initialURL;
@property (copy) NSString *initialTitle;
@property (copy) NSString *initialText;
@property (assign) CGFloat initialWidth;
@property (assign) CGFloat initialHeight;
@end

@implementation UraniumWindowController

- (NSImage *)loadUraniumIcon {
  NSArray<NSString *> *paths = @[
    @"assets/logo.png",
    @"/usr/local/share/uranium/logo.png",
    @"/opt/homebrew/share/uranium/logo.png"
  ];
  for (NSString *path in paths) {
    if ([[NSFileManager defaultManager] fileExistsAtPath:path]) {
      return [[NSImage alloc] initWithContentsOfFile:path];
    }
  }
  return nil;
}

- (void)setupMainMenu {
  NSMenu *menubar = [[NSMenu alloc] init];

  /* App menu */
  NSMenuItem *appMenuItem = [[NSMenuItem alloc] init];
  [menubar addItem:appMenuItem];
  NSMenu *appMenu = [[NSMenu alloc] initWithTitle:@"Uranium"];
  [appMenu addItemWithTitle:@"Quit Uranium" action:@selector(terminate:) keyEquivalent:@"q"];
  [appMenuItem setSubmenu:appMenu];

  /* Edit menu (required in Cocoa for Cmd+C / Cmd+V / Cmd+X / Cmd+A inside URL bar & WebView) */
  NSMenuItem *editMenuItem = [[NSMenuItem alloc] init];
  [menubar addItem:editMenuItem];
  NSMenu *editMenu = [[NSMenu alloc] initWithTitle:@"Edit"];
  [editMenu addItemWithTitle:@"Undo" action:@selector(undo:) keyEquivalent:@"z"];
  [editMenu addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
  [editMenu addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
  [editMenu addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
  [editMenu addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
  [editMenuItem setSubmenu:editMenu];

  /* View / Navigation menu */
  NSMenuItem *viewMenuItem = [[NSMenuItem alloc] init];
  [menubar addItem:viewMenuItem];
  NSMenu *viewMenu = [[NSMenu alloc] initWithTitle:@"Navigate"];
  NSMenuItem *focusItem = [[NSMenuItem alloc] initWithTitle:@"Focus Address Bar" action:@selector(focusAddressBar:) keyEquivalent:@"l"];
  [focusItem setTarget:self];
  [viewMenu addItem:focusItem];
  NSMenuItem *reloadItem = [[NSMenuItem alloc] initWithTitle:@"Reload Page" action:@selector(onReload:) keyEquivalent:@"r"];
  [reloadItem setTarget:self];
  [viewMenu addItem:reloadItem];
  NSMenuItem *backItem = [[NSMenuItem alloc] initWithTitle:@"Back" action:@selector(onBack:) keyEquivalent:@"["];
  [backItem setTarget:self];
  [viewMenu addItem:backItem];
  NSMenuItem *fwdItem = [[NSMenuItem alloc] initWithTitle:@"Forward" action:@selector(onForward:) keyEquivalent:@"]"];
  [fwdItem setTarget:self];
  [viewMenu addItem:fwdItem];
  NSMenuItem *closeItem = [[NSMenuItem alloc] initWithTitle:@"Close Window" action:@selector(performClose:) keyEquivalent:@"w"];
  [viewMenu addItem:closeItem];
  [viewMenuItem setSubmenu:viewMenu];

  [NSApp setMainMenu:menubar];
}

- (void)navigateToString:(NSString *)raw {
  NSString *trimmed = [raw stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
  if (trimmed.length == 0) return;
  if (![trimmed hasPrefix:@"http://"] && ![trimmed hasPrefix:@"https://"]) {
    if ([trimmed containsString:@"."] && ![trimmed containsString:@" "]) {
      trimmed = [@"https://" stringByAppendingString:trimmed];
    } else {
      return;
    }
  }
  NSURL *nsurl = [NSURL URLWithString:trimmed];
  if (nsurl) {
    self.urlField.stringValue = trimmed;
    [self.webView loadRequest:[NSURLRequest requestWithURL:nsurl]];
  }
}

- (void)focusAddressBar:(id)sender {
  (void)sender;
  [self.window makeFirstResponder:self.urlField];
  [self.urlField selectText:nil];
}

- (void)onBack:(id)sender {
  (void)sender;
  if (self.webView.canGoBack) [self.webView goBack];
}

- (void)onForward:(id)sender {
  (void)sender;
  if (self.webView.canGoForward) [self.webView goForward];
}

- (void)onReload:(id)sender {
  (void)sender;
  [self.webView reload];
}

- (void)onGo:(id)sender {
  (void)sender;
  [self navigateToString:self.urlField.stringValue];
}

- (void)controlTextDidEndEditing:(NSNotification *)obj {
  if (obj.object == self.urlField) {
    NSNumber *movement = obj.userInfo[@"NSTextMovement"];
    if (movement && movement.integerValue == NSReturnTextMovement) {
      [self navigateToString:self.urlField.stringValue];
    }
  }
}

- (void)updateNavButtons {
  [self.backBtn setEnabled:self.webView.canGoBack];
  [self.forwardBtn setEnabled:self.webView.canGoForward];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
  (void)notification;

  NSImage *icon = [self loadUraniumIcon];
  if (icon) {
    [NSApp setApplicationIconImage:icon];
  }

  [self setupMainMenu];

  CGFloat w = self.initialWidth > 360 ? self.initialWidth : 1120;
  CGFloat h = self.initialHeight > 280 ? self.initialHeight : 740;
  NSRect screenFrame = [[NSScreen mainScreen] visibleFrame];
  CGFloat x = screenFrame.origin.x + (screenFrame.size.width - w) * 0.5;
  CGFloat y = screenFrame.origin.y + (screenFrame.size.height - h) * 0.5;
  NSRect frame = NSMakeRect(x, y, w, h);

  self.window = [[NSWindow alloc]
      initWithContentRect:frame
                styleMask:(NSWindowStyleMaskTitled |
                           NSWindowStyleMaskClosable |
                           NSWindowStyleMaskMiniaturizable |
                           NSWindowStyleMaskResizable)
                  backing:NSBackingStoreBuffered
                    defer:NO];
  [self.window setDelegate:self];
  [self.window setTitle:(self.initialTitle.length > 0 ? self.initialTitle : @"Uranium Web Window")];
  [self.window setMinSize:NSMakeSize(420, 320)];
  [self.window setBackgroundColor:[NSColor colorWithRed:0.07 green:0.08 blue:0.10 alpha:1.0]];

  NSView *content = [self.window contentView];
  NSRect bounds = [content bounds];
  CGFloat barH = 44.0;

  /* Top toolbar container */
  NSView *toolbar = [[NSView alloc] initWithFrame:NSMakeRect(0, bounds.size.height - barH, bounds.size.width, barH)];
  [toolbar setAutoresizingMask:(NSViewWidthSizable | NSViewMinYMargin)];
  [toolbar setWantsLayer:YES];
  toolbar.layer.backgroundColor = [NSColor colorWithRed:0.07 green:0.08 blue:0.11 alpha:1.0].CGColor;
  [content addSubview:toolbar];

  /* Hairline divider beneath toolbar */
  NSView *divider = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, bounds.size.width, 1.0)];
  [divider setAutoresizingMask:NSViewWidthSizable];
  [divider setWantsLayer:YES];
  divider.layer.backgroundColor = [NSColor colorWithRed:0.18 green:0.20 blue:0.25 alpha:1.0].CGColor;
  [toolbar addSubview:divider];

  /* Back / Forward / Reload buttons */
  self.backBtn = [[NSButton alloc] initWithFrame:NSMakeRect(10, 9, 28, 26)];
  [self.backBtn setTitle:@"‹"];
  [self.backBtn setBezelStyle:NSBezelStyleRounded];
  [self.backBtn setTarget:self];
  [self.backBtn setAction:@selector(onBack:)];
  [toolbar addSubview:self.backBtn];

  self.forwardBtn = [[NSButton alloc] initWithFrame:NSMakeRect(42, 9, 28, 26)];
  [self.forwardBtn setTitle:@"›"];
  [self.forwardBtn setBezelStyle:NSBezelStyleRounded];
  [self.forwardBtn setTarget:self];
  [self.forwardBtn setAction:@selector(onForward:)];
  [toolbar addSubview:self.forwardBtn];

  self.reloadBtn = [[NSButton alloc] initWithFrame:NSMakeRect(74, 9, 28, 26)];
  [self.reloadBtn setTitle:@"↻"];
  [self.reloadBtn setBezelStyle:NSBezelStyleRounded];
  [self.reloadBtn setTarget:self];
  [self.reloadBtn setAction:@selector(onReload:)];
  [toolbar addSubview:self.reloadBtn];

  /* Editable URL bar */
  CGFloat fieldX = 110;
  CGFloat goW = 62;
  CGFloat spinW = 20;
  CGFloat fieldW = bounds.size.width - fieldX - goW - spinW - 24;
  self.urlField = [[NSTextField alloc] initWithFrame:NSMakeRect(fieldX, 10, fieldW, 24)];
  [self.urlField setAutoresizingMask:NSViewWidthSizable];
  [self.urlField setPlaceholderString:@"https://example.com"];
  [self.urlField setBezelStyle:NSTextFieldRoundedBezel];
  [self.urlField setDelegate:self];
  [self.urlField setTarget:self];
  [self.urlField setAction:@selector(onGo:)];
  if (self.initialURL.length > 0) {
    self.urlField.stringValue = self.initialURL;
  }
  [toolbar addSubview:self.urlField];

  /* Loading spinner */
  self.spinner = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(bounds.size.width - goW - spinW - 14, 14, 16, 16)];
  [self.spinner setStyle:NSProgressIndicatorStyleSpinning];
  [self.spinner setControlSize:NSControlSizeSmall];
  [self.spinner setDisplayedWhenStopped:NO];
  [self.spinner setAutoresizingMask:NSViewMinXMargin];
  [toolbar addSubview:self.spinner];

  /* Go / Open button */
  self.goBtn = [[NSButton alloc] initWithFrame:NSMakeRect(bounds.size.width - goW - 10, 9, goW, 26)];
  [self.goBtn setTitle:@"Open"];
  [self.goBtn setBezelStyle:NSBezelStyleRounded];
  [self.goBtn setAutoresizingMask:NSViewMinXMargin];
  [self.goBtn setTarget:self];
  [self.goBtn setAction:@selector(onGo:)];
  [toolbar addSubview:self.goBtn];

  /* Embedded WKWebView configuration */
  WKWebViewConfiguration *cfg = [[WKWebViewConfiguration alloc] init];
  cfg.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeNone;
  if (@available(macOS 11.0, *)) {
    WKWebpagePreferences *pagePrefs = [[WKWebpagePreferences alloc] init];
    pagePrefs.allowsContentJavaScript = YES;
    cfg.defaultWebpagePreferences = pagePrefs;
  }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  cfg.preferences.javaScriptEnabled = YES;
#pragma clang diagnostic pop
  cfg.preferences.javaScriptCanOpenWindowsAutomatically = YES;

  NSRect webFrame = NSMakeRect(0, 0, bounds.size.width, bounds.size.height - barH);
  self.webView = [[WKWebView alloc] initWithFrame:webFrame configuration:cfg];
  [self.webView setAutoresizingMask:(NSViewWidthSizable | NSViewHeightSizable)];
  [self.webView setNavigationDelegate:self];
  [self.webView setUIDelegate:self];
  [self.webView setAllowsBackForwardNavigationGestures:YES];
  [self.webView setCustomUserAgent:@"Mozilla/5.0 (Macintosh; Intel Mac OS X 14_0) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.0 Safari/605.1.15 Uranium"];
  [content addSubview:self.webView];

  /* Load initial URL or built-in page */
  if (self.initialURL.length > 0 && ([self.initialURL hasPrefix:@"http://"] || [self.initialURL hasPrefix:@"https://"])) {
    [self navigateToString:self.initialURL];
  } else {
    NSString *txt = self.initialText.length > 0 ? self.initialText : @"Uranium Web Window ready. Enter a URL above.";
    NSString *escaped = [[txt stringByReplacingOccurrencesOfString:@"&" withString:@"&amp;"]
                              stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"];
    NSString *html = [NSString stringWithFormat:
        @"<!doctype html><html><head><meta charset='utf-8'></head>"
        @"<body style='background:#0c0e11;color:#e6e9ef;font-family:-apple-system,BlinkMacSystemFont,sans-serif;"
        @"padding:28px;line-height:1.55;white-space:pre-wrap'>%@</body></html>",
        escaped];
    [self.webView loadHTMLString:html baseURL:nil];
  }

  [self updateNavButtons];
  [self.window makeKeyAndOrderFront:nil];
  [NSApp activateIgnoringOtherApps:YES];
}

/* WKNavigationDelegate */
- (void)webView:(WKWebView *)webView didStartProvisionalNavigation:(WKNavigation *)navigation {
  (void)navigation;
  [self.spinner startAnimation:nil];
  if (webView.URL.absoluteString.length > 0) {
    self.urlField.stringValue = webView.URL.absoluteString;
  }
  [self updateNavButtons];
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation {
  (void)navigation;
  [self.spinner stopAnimation:nil];
  if (webView.URL.absoluteString.length > 0) {
    self.urlField.stringValue = webView.URL.absoluteString;
  }
  if (webView.title.length > 0) {
    [self.window setTitle:[NSString stringWithFormat:@"%@ — Uranium", webView.title]];
  }
  [self updateNavButtons];
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error {
  (void)navigation;
  [self.spinner stopAnimation:nil];
  [self updateNavButtons];
  NSString *msg = [[error localizedDescription] stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"];
  NSString *html = [NSString stringWithFormat:
      @"<!doctype html><html><body style='background:#0c0e11;color:#f5a623;font-family:-apple-system,sans-serif;padding:28px'>"
      @"<h2>Could not load page</h2><p style='color:#cbd5e1'>%@</p></body></html>", msg];
  [webView loadHTMLString:html baseURL:nil];
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error {
  (void)webView; (void)navigation; (void)error;
  [self.spinner stopAnimation:nil];
  [self updateNavButtons];
}

/* Keep target="_blank" popups inside Uranium's own window instead of launching Safari */
- (WKWebView *)webView:(WKWebView *)webView
createWebViewWithConfiguration:(WKWebViewConfiguration *)configuration
   forNavigationAction:(WKNavigationAction *)navigationAction
        windowFeatures:(WKWindowFeatures *)windowFeatures {
  (void)configuration; (void)windowFeatures;
  if (!navigationAction.targetFrame) {
    [webView loadRequest:navigationAction.request];
  }
  return nil;
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
  (void)sender;
  return YES;
}

- (void)windowWillClose:(NSNotification *)notification {
  (void)notification;
  [self.webView stopLoading];
  [NSApp terminate:nil];
}

@end

int uranium_open_window(const UraniumWindowSpec *spec) {
  @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

    static UraniumWindowController *g_ctrl = nil;
    UraniumWindowController *ctrl = [[UraniumWindowController alloc] init];
    g_ctrl = ctrl;
    ctrl.initialWidth = (spec && spec->width > 360) ? spec->width : 1120;
    ctrl.initialHeight = (spec && spec->height > 280) ? spec->height : 740;
    if (spec && spec->url && spec->url[0]) {
      ctrl.initialURL = [NSString stringWithUTF8String:spec->url];
    }
    if (spec && spec->title && spec->title[0]) {
      ctrl.initialTitle = [NSString stringWithUTF8String:spec->title];
    }
    if (spec && spec->rendered_text && spec->rendered_text[0]) {
      ctrl.initialText = [NSString stringWithUTF8String:spec->rendered_text];
    }

    [NSApp setDelegate:ctrl];
    [NSApp run];
  }
  return 0;
}
