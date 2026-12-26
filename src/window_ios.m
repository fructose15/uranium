/*
 * window_ios.m — Native iOS embedded WKWebView browser window for Uranium CLI.
 * Full parity with desktop embedded windows: toolbar (Back/Forward/Reload/URL bar/Go),
 * spinner, JS/media playback, error page, and target=_blank containment inside Uranium.
 * NEVER launches Safari.
 */
#import <UIKit/UIKit.h>
#import <WebKit/WebKit.h>
#include "window.h"

@interface UraniumIOSBrowserVC : UIViewController <WKNavigationDelegate, WKUIDelegate, UITextFieldDelegate>
@property (strong) WKWebView *webView;
@property (strong) UITextField *urlField;
@property (strong) UIButton *backBtn;
@property (strong) UIButton *fwdBtn;
@property (strong) UIButton *reloadBtn;
@property (strong) UIActivityIndicatorView *spinner;
@property (copy) NSString *initialURL;
@property (copy) NSString *initialText;
@end

@implementation UraniumIOSBrowserVC

- (void)viewDidLoad {
  [super viewDidLoad];
  self.view.backgroundColor = [UIColor colorWithRed:0.07 green:0.08 blue:0.11 alpha:1.0];

  UIView *toolbar = [[UIView alloc] init];
  toolbar.translatesAutoresizingMaskIntoConstraints = NO;
  toolbar.backgroundColor = [UIColor colorWithRed:0.07 green:0.08 blue:0.11 alpha:1.0];
  [self.view addSubview:toolbar];

  self.backBtn = [UIButton buttonWithType:UIButtonTypeSystem];
  self.backBtn.translatesAutoresizingMaskIntoConstraints = NO;
  [self.backBtn setTitle:@"‹" forState:UIControlStateNormal];
  [self.backBtn addTarget:self action:@selector(onBack) forControlEvents:UIControlEventTouchUpInside];
  [toolbar addSubview:self.backBtn];

  self.fwdBtn = [UIButton buttonWithType:UIButtonTypeSystem];
  self.fwdBtn.translatesAutoresizingMaskIntoConstraints = NO;
  [self.fwdBtn setTitle:@"›" forState:UIControlStateNormal];
  [self.fwdBtn addTarget:self action:@selector(onForward) forControlEvents:UIControlEventTouchUpInside];
  [toolbar addSubview:self.fwdBtn];

  self.reloadBtn = [UIButton buttonWithType:UIButtonTypeSystem];
  self.reloadBtn.translatesAutoresizingMaskIntoConstraints = NO;
  [self.reloadBtn setTitle:@"↻" forState:UIControlStateNormal];
  [self.reloadBtn addTarget:self action:@selector(onReload) forControlEvents:UIControlEventTouchUpInside];
  [toolbar addSubview:self.reloadBtn];

  self.urlField = [[UITextField alloc] init];
  self.urlField.translatesAutoresizingMaskIntoConstraints = NO;
  self.urlField.borderStyle = UITextBorderStyleRoundedRect;
  self.urlField.placeholder = @"https://example.com";
  self.urlField.keyboardType = UIKeyboardTypeURL;
  self.urlField.autocapitalizationType = UITextAutocapitalizationTypeNone;
  self.urlField.autocorrectionType = UITextAutocorrectionTypeNo;
  self.urlField.returnKeyType = UIReturnKeyGo;
  self.urlField.delegate = self;
  [toolbar addSubview:self.urlField];

  self.spinner = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
  self.spinner.translatesAutoresizingMaskIntoConstraints = NO;
  self.spinner.hidesWhenStopped = YES;
  [toolbar addSubview:self.spinner];

  UIButton *goBtn = [UIButton buttonWithType:UIButtonTypeSystem];
  goBtn.translatesAutoresizingMaskIntoConstraints = NO;
  [goBtn setTitle:@"Open" forState:UIControlStateNormal];
  [goBtn addTarget:self action:@selector(onGo) forControlEvents:UIControlEventTouchUpInside];
  [toolbar addSubview:goBtn];

  WKWebViewConfiguration *cfg = [[WKWebViewConfiguration alloc] init];
  cfg.allowsInlineMediaPlayback = YES;
  cfg.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeNone;
  if (@available(iOS 14.0, *)) {
    WKWebpagePreferences *prefs = [[WKWebpagePreferences alloc] init];
    prefs.allowsContentJavaScript = YES;
    cfg.defaultWebpagePreferences = prefs;
  }

  self.webView = [[WKWebView alloc] initWithFrame:CGRectZero configuration:cfg];
  self.webView.translatesAutoresizingMaskIntoConstraints = NO;
  self.webView.navigationDelegate = self;
  self.webView.UIDelegate = self;
  self.webView.allowsBackForwardNavigationGestures = YES;
  [self.view addSubview:self.webView];

  UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
  [NSLayoutConstraint activateConstraints:@[
    [toolbar.topAnchor constraintEqualToAnchor:safe.topAnchor],
    [toolbar.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],
    [toolbar.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
    [toolbar.heightAnchor constraintEqualToConstant:44],

    [self.backBtn.leadingAnchor constraintEqualToAnchor:toolbar.leadingAnchor constant:8],
    [self.backBtn.centerYAnchor constraintEqualToAnchor:toolbar.centerYAnchor],
    [self.backBtn.widthAnchor constraintEqualToConstant:28],

    [self.fwdBtn.leadingAnchor constraintEqualToAnchor:self.backBtn.trailingAnchor constant:2],
    [self.fwdBtn.centerYAnchor constraintEqualToAnchor:toolbar.centerYAnchor],
    [self.fwdBtn.widthAnchor constraintEqualToConstant:28],

    [self.reloadBtn.leadingAnchor constraintEqualToAnchor:self.fwdBtn.trailingAnchor constant:2],
    [self.reloadBtn.centerYAnchor constraintEqualToAnchor:toolbar.centerYAnchor],
    [self.reloadBtn.widthAnchor constraintEqualToConstant:28],

    [goBtn.trailingAnchor constraintEqualToAnchor:toolbar.trailingAnchor constant:-8],
    [goBtn.centerYAnchor constraintEqualToAnchor:toolbar.centerYAnchor],
    [goBtn.widthAnchor constraintEqualToConstant:48],

    [self.spinner.trailingAnchor constraintEqualToAnchor:goBtn.leadingAnchor constant:-4],
    [self.spinner.centerYAnchor constraintEqualToAnchor:toolbar.centerYAnchor],

    [self.urlField.leadingAnchor constraintEqualToAnchor:self.reloadBtn.trailingAnchor constant:6],
    [self.urlField.trailingAnchor constraintEqualToAnchor:self.spinner.leadingAnchor constant:-6],
    [self.urlField.centerYAnchor constraintEqualToAnchor:toolbar.centerYAnchor],
    [self.urlField.heightAnchor constraintEqualToConstant:32],

    [self.webView.topAnchor constraintEqualToAnchor:toolbar.bottomAnchor],
    [self.webView.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],
    [self.webView.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
    [self.webView.bottomAnchor constraintEqualToAnchor:self.view.bottomAnchor],
  ]];

  if (self.initialURL.length > 0 &&
      ([self.initialURL hasPrefix:@"http://"] || [self.initialURL hasPrefix:@"https://"])) {
    [self navigateToString:self.initialURL];
  } else {
    NSString *txt = self.initialText.length > 0 ? self.initialText : @"Uranium Web Window ready.";
    NSString *escaped = [[txt stringByReplacingOccurrencesOfString:@"&" withString:@"&amp;"]
                              stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"];
    NSString *html = [NSString stringWithFormat:
        @"<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'></head>"
        @"<body style='background:#0c0e11;color:#e6e9ef;font-family:-apple-system,sans-serif;padding:20px;white-space:pre-wrap'>%@</body></html>",
        escaped];
    [self.webView loadHTMLString:html baseURL:nil];
  }
  [self updateButtons];
}

- (void)updateButtons {
  self.backBtn.enabled = self.webView.canGoBack;
  self.fwdBtn.enabled = self.webView.canGoForward;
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
    self.urlField.text = trimmed;
    [self.webView loadRequest:[NSURLRequest requestWithURL:nsurl]];
  }
}

- (void)onBack { if (self.webView.canGoBack) [self.webView goBack]; }
- (void)onForward { if (self.webView.canGoForward) [self.webView goForward]; }
- (void)onReload { [self.webView reload]; }
- (void)onGo { [self.urlField resignFirstResponder]; [self navigateToString:self.urlField.text]; }
- (BOOL)textFieldShouldReturn:(UITextField *)textField { (void)textField; [self onGo]; return YES; }

- (void)webView:(WKWebView *)webView didStartProvisionalNavigation:(WKNavigation *)navigation {
  (void)navigation;
  [self.spinner startAnimating];
  if (webView.URL.absoluteString.length > 0) self.urlField.text = webView.URL.absoluteString;
  [self updateButtons];
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation {
  (void)navigation;
  [self.spinner stopAnimating];
  if (webView.URL.absoluteString.length > 0) self.urlField.text = webView.URL.absoluteString;
  [self updateButtons];
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error {
  (void)navigation;
  [self.spinner stopAnimating];
  [self updateButtons];
  NSString *msg = [[error localizedDescription] stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"];
  NSString *html = [NSString stringWithFormat:
      @"<!doctype html><html><body style='background:#0c0e11;color:#f5a623;font-family:-apple-system,sans-serif;padding:20px'>"
      @"<h2>Could not load page</h2><p style='color:#cbd5e1'>%@</p></body></html>", msg];
  [webView loadHTMLString:html baseURL:nil];
}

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

@end

int uranium_open_window(const UraniumWindowSpec *spec) {
  @autoreleasepool {
    UIWindow *win = [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
    UraniumIOSBrowserVC *vc = [[UraniumIOSBrowserVC alloc] init];
    if (spec && spec->url && spec->url[0]) {
      vc.initialURL = [NSString stringWithUTF8String:spec->url];
    }
    if (spec && spec->rendered_text && spec->rendered_text[0]) {
      vc.initialText = [NSString stringWithUTF8String:spec->rendered_text];
    }
    win.rootViewController = vc;
    [win makeKeyAndVisible];
  }
  return 0;
}
