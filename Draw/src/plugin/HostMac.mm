// macOS: presentation, appearance, clipboard, input method and printing.
// Presentation, printing and the input view come from 4D Chart, Copyright (c) 2026 Keisuke Miyako (MIT);
// see THIRD-PARTY-NOTICES/4D-Chart.txt.
#include "Adapter.h"
#include "../core/Text.h"
#include "../render/Renderer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#import <AppKit/AppKit.h>
#import <PDFKit/PDFKit.h>

namespace dr::plugin {

double backingScale(const DrawTarget& t) {
    if (!t.context) return 1;
    CGSize s = CGContextConvertSizeToDeviceSpace(static_cast<CGContextRef>(t.context), CGSizeMake(1, 1));
    double scale = std::fabs(s.width);
    return scale >= 1 && scale <= 4 ? scale : 1;
}

// 4D hands over a flipped context (window update) or an unflipped one (FORM SCREENSHOT, printing);
// a negative y scale means flipped. Leaves the origin at the area's bottom left, y up.
static void enter(CGContextRef c, const DrawTarget& t) {
    CGContextSaveGState(c);
    if (CGContextGetCTM(c).d < 0) {
        CGContextTranslateCTM(c, t.area.x, t.area.bottom());
        CGContextScaleCTM(c, 1, -1);
    } else {
        CGContextTranslateCTM(c, t.area.x, t.portHeight - t.area.bottom());
    }
    CGContextClipToRect(c, CGRectMake(0, 0, t.area.width, t.area.height));
}
void present(const DrawTarget& t, const void* pixels, int w, int h, std::size_t row) {
    auto c = static_cast<CGContextRef>(t.context);
    if (!c || w <= 0 || h <= 0) return;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGDataProviderRef provider = CGDataProviderCreateWithData(nullptr, pixels, row * std::size_t(h), nullptr);
    CGImageRef image = CGImageCreate(std::size_t(w), std::size_t(h), 8, 32, row, space,
                                     CGBitmapInfo(kCGBitmapByteOrder32Little) | CGBitmapInfo(kCGImageAlphaPremultipliedFirst),
                                     provider, nullptr, false, kCGRenderingIntentDefault);
    if (image) {
        enter(c, t);
        CGContextSetInterpolationQuality(c, kCGInterpolationNone);
        CGContextDrawImage(c, CGRectMake(0, 0, t.area.width, t.area.height), image);
        CGContextRestoreGState(c);
        CGImageRelease(image);
    }
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(space);
}
bool presentPdf(const DrawTarget& t, const Bytes& pdf) {
    auto c = static_cast<CGContextRef>(t.context);
    if (!c) return false;
    CGDataProviderRef provider = CGDataProviderCreateWithData(nullptr, pdf.data(), pdf.size(), nullptr);
    CGPDFDocumentRef d = CGPDFDocumentCreateWithProvider(provider);
    CGPDFPageRef page = d ? CGPDFDocumentGetPage(d, 1) : nullptr;
    if (page) { enter(c, t); CGContextDrawPDFPage(c, page); CGContextRestoreGState(c); }
    if (d) CGPDFDocumentRelease(d);
    CGDataProviderRelease(provider);
    return page != nullptr;
}

bool darkMode() {
    @autoreleasepool {
        NSAppearance* a = NSApp ? NSApp.effectiveAppearance : NSAppearance.currentDrawingAppearance;
        return [[a bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]] isEqualToString:NSAppearanceNameDarkAqua];
    }
}
bool mouseButtonDown() { return NSEvent.pressedMouseButtons & 1; }
void setCursor(const std::string& n) {
    @autoreleasepool {
        NSCursor* c = NSCursor.arrowCursor;
        if (n == "cross") c = NSCursor.crosshairCursor;
        else if (n == "ibeam") c = NSCursor.IBeamCursor;
        else if (n == "move") c = NSCursor.openHandCursor;
        else if (n == "rotate") c = NSCursor.closedHandCursor;
        else if (n == "resize-ew") c = NSCursor.resizeLeftRightCursor;
        else if (n == "resize-ns") c = NSCursor.resizeUpDownCursor;
        else if (n.rfind("resize", 0) == 0) c = NSCursor.crosshairCursor;       // AppKit has no public diagonal cursor before 15
        if (NSCursor.currentCursor != c) [c set];
    }
}

// ---- clipboard ----------------------------------------------------------------------------------------------------

static Bytes bytesOf(NSData* d) { auto* p = static_cast<const std::uint8_t*>(d.bytes); return d.length ? Bytes(p, p + d.length) : Bytes{}; }
static NSData* dataOf(const Bytes& b) { return [NSData dataWithBytes:b.data() length:b.size()]; }
static NSString* const kSvg = @"public.svg-image";

Result<PictureValue> readClipboardPicture() {
    @autoreleasepool {
        NSPasteboard* p = NSPasteboard.generalPasteboard;
        // PNG and SVG as they are: they may hold a drawing.
        Bytes svg = bytesOf([p dataForType:kSvg]), png = bytesOf([p dataForType:NSPasteboardTypePNG]);
        if (!svg.empty() && (png.empty() || render::embeddedDocument(svg))) return {{svg, "image/svg+xml"}};
        if (!png.empty()) return {{png, "image/png"}};
        if (NSData* d = [p dataForType:NSPasteboardTypePDF]) {
            NSPDFImageRep* r = [NSPDFImageRep imageRepWithData:d];
            NSSize s = r.bounds.size;
            if (r && s.width >= 1 && s.height >= 1 && s.width * s.height * 4 <= 100e6) {
                NSBitmapImageRep* b = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:NSInteger(std::ceil(s.width * 2)) pixelsHigh:NSInteger(std::ceil(s.height * 2))
                    bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0] autorelease];
                b.size = s;
                [NSGraphicsContext saveGraphicsState];
                NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:b];
                [r drawInRect:NSMakeRect(0, 0, s.width, s.height)];
                [NSGraphicsContext restoreGraphicsState];
                Bytes out = bytesOf([b representationUsingType:NSBitmapImageFileTypePNG properties:@{}]);
                if (!out.empty()) return {{out, "image/png"}};
            }
        }
        NSImage* image = [[[NSImage alloc] initWithPasteboard:p] autorelease];
        CGImageRef cg = [image CGImageForProposedRect:nullptr context:nil hints:nil];
        if (!cg) return {{}, Err::clipboardNoPicture};
        NSBitmapImageRep* rep = [[[NSBitmapImageRep alloc] initWithCGImage:cg] autorelease];
        rep.size = image.size;
        Bytes out = bytesOf([rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]);
        return out.empty() ? Result<PictureValue>{{}, Err::clipboardNoPicture} : Result<PictureValue>{{out, "image/png"}};
    }
}
Err writeClipboardPicture(const Bytes& png, const Bytes& svg) {
    @autoreleasepool {
        NSPasteboard* p = NSPasteboard.generalPasteboard;
        [p clearContents];
        bool ok = [p setData:dataOf(png) forType:NSPasteboardTypePNG];
        if (!svg.empty()) ok = [p setData:dataOf(svg) forType:kSvg] && ok;
        return ok ? Err::ok : Err::pictureNotSet;
    }
}
std::string readClipboardText() {
    @autoreleasepool { const char* s = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString].UTF8String; return s ? s : ""; }
}
void writeClipboardText(const std::string& s) {
    @autoreleasepool {
        [NSPasteboard.generalPasteboard clearContents];
        if (NSString* n = [NSString stringWithUTF8String:s.c_str()]) [NSPasteboard.generalPasteboard setString:n forType:NSPasteboardTypeString];
    }
}

std::string nativePath(const std::string& path) {
    if (path.empty() || path[0] == '/' || path.find(':') == std::string::npos) return path;
    @autoreleasepool {
        CFStringRef s = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(path.data()), CFIndex(path.size()), kCFStringEncodingUTF8, false);
        if (!s) return path;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        CFURLRef url = CFURLCreateWithFileSystemPath(nullptr, s, kCFURLHFSPathStyle, path.back() == ':');
#pragma clang diagnostic pop
        CFRelease(s);
        if (!url) return path;
        char b[4096];
        std::string out = path;
        if (CFURLGetFileSystemRepresentation(url, true, reinterpret_cast<UInt8*>(b), sizeof b)) out = b;
        if (path.back() == ':' && out.back() != '/') out += '/';
        CFRelease(url);
        return out;
    }
}

// ---- printing --------------------------------------------------------------------------------------------------------

// 4D reports the print queue's name (HP_OfficeJet_9010), AppKit wants the display name.
static NSPrinter* printerNamed(const std::string& name) {
    NSString* n = name.empty() ? nil : [NSString stringWithUTF8String:name.c_str()];
    if (!n) return nil;
    if (NSPrinter* p = [NSPrinter printerWithName:n]) return p;
    PMPrinter queue = PMPrinterCreateFromPrinterID((__bridge CFStringRef)n);
    if (!queue) return nil;
    NSString* display = (__bridge NSString*)PMPrinterGetName(queue);
    NSPrinter* p = display ? [NSPrinter printerWithName:display] : nil;
    PMRelease(queue);
    return p;
}
Err print(const PrintJob& job) {
    @autoreleasepool {
        if (job.pdf.empty() || !NSApp) return Err::disabled;
        PDFDocument* d = [[[PDFDocument alloc] initWithData:dataOf(job.pdf)] autorelease];
        if (!d) return Err::disabled;
        NSPrintInfo* info = [[[NSPrintInfo sharedPrintInfo] copy] autorelease];
        info.horizontallyCentered = info.verticallyCentered = YES;
        info.orientation = job.pageWidth > job.pageHeight ? NSPaperOrientationLandscape : NSPaperOrientationPortrait;
        if (job.paper) {
            info.paperSize = NSMakeSize(job.pageWidth, job.pageHeight);
            info.leftMargin = info.rightMargin = info.topMargin = info.bottomMargin = 0;
        }
        if (NSPrinter* p = printerNamed(job.printer)) info.printer = p;
        bool toFile = !job.outputPath.empty();
        if (toFile) {
            NSString* path = [NSString stringWithUTF8String:job.outputPath.c_str()];
            if (!path) return Err::notFound;
            info.jobDisposition = NSPrintSaveJob;
            info.dictionary[NSPrintJobSavingURL] = [NSURL fileURLWithPath:path];
        }
        NSPrintOperation* o = [d printOperationForPrintInfo:info scalingMode:kPDFPrintPageScaleDownToFit autoRotate:NO];
        if (!o) return Err::disabled;
        o.jobTitle = [NSString stringWithUTF8String:job.title.c_str()];
        o.showsPrintPanel = job.dialog && !toFile;
        o.showsProgressPanel = job.cancellable;
        return [o runOperation] ? Err::ok : Err::cancelled;
    }
}

}  // namespace dr::plugin

// ---- text input -------------------------------------------------------------------------------------------------------
// While text is typed, a 1 x 1 view in the area's window is first responder and routes keys through
// interpretKeyEvents:, so the input method sees them. It never takes the mouse. Ending may run in 4D's own
// process context, where HIToolbox must not be called: the view only gives up first responder.

@interface DRTextInputView : NSView <NSTextInputClient> {
@public
    dr::plugin::TextInputClient* client;          // null: detached
    dr::Rect area;
    NSResponder* previous;                        // not retained: 4D's own responder
    NSView* target;                               // not retained: the view under the area, redisplayed after input
    NSString* marked;
}
@end

static std::u16string toUtf16(id string) {
    NSString* s = [string isKindOfClass:NSAttributedString.class] ? [(NSAttributedString*)string string] : (NSString*)string;
    std::u16string w(s.length, u'\0');
    if (s.length) [s getCharacters:reinterpret_cast<unichar*>(w.data()) range:NSMakeRange(0, s.length)];
    return w;
}

@implementation DRTextInputView
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isFlipped { return YES; }
- (NSView*)hitTest:(NSPoint)point { return nil; }
- (BOOL)resignFirstResponder {
    // The focus moved (a click in another field). The responder chain is changing: detach without touching it.
    if (client) {
        auto* c = client;
        client = nullptr;
        c->focusLost();
        [target setNeedsDisplay:YES];
        [self retain];
        dispatch_async(dispatch_get_main_queue(), ^{ [self removeFromSuperview]; [self release]; });
    }
    return YES;
}
- (void)dealloc { [marked release]; [super dealloc]; }
- (void)changed { [target setNeedsDisplay:YES]; }
- (void)keyDown:(NSEvent*)event {
    if (!client) return;
    if (event.modifierFlags & NSEventModifierFlagCommand) { [previous keyDown:event]; return; }
    [self interpretKeyEvents:@[ event ]];
    [self changed];
}
- (void)insertText:(id)string replacementRange:(NSRange)range {
    if (!client) return;
    [marked release];
    marked = nil;
    client->insertText(toUtf16(string));
    [self changed];
}
- (void)setMarkedText:(id)string selectedRange:(NSRange)selected replacementRange:(NSRange)range {
    if (!client) return;
    std::u16string w = toUtf16(string);
    [marked release];
    marked = w.empty() ? nil : [[NSString alloc] initWithCharacters:reinterpret_cast<const unichar*>(w.data()) length:w.size()];
    client->setMarkedText(w, std::int32_t(std::min<NSUInteger>(selected.location, w.size())));
    [self changed];
}
- (void)unmarkText {
    if (!client || !marked) return;
    std::u16string w = toUtf16(marked);
    [marked release];
    marked = nil;
    client->insertText(w);
    [self changed];
}
- (BOOL)hasMarkedText { return marked.length > 0; }
- (NSRange)markedRange { return marked.length ? NSMakeRange(0, marked.length) : NSMakeRange(NSNotFound, 0); }
- (NSRange)selectedRange { return NSMakeRange(marked.length, 0); }
- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText { return @[]; }
- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual { return nil; }
- (NSUInteger)characterIndexForPoint:(NSPoint)point { return NSNotFound; }
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual {
    auto r = client ? client->caret() : std::nullopt;
    NSView* host = self.superview;
    if (!r || !host || !self.window) return NSZeroRect;
    NSRect n = NSMakeRect(area.x + r->x, area.y + r->y, std::max(1.0, r->width), std::max(1.0, r->height));
    if (!host.isFlipped) n.origin.y = host.bounds.size.height - NSMaxY(n);
    return [self.window convertRectToScreen:[host convertRect:n toView:nil]];
}
- (void)doCommandBySelector:(SEL)selector {
    if (!client) return;
    using dr::ui::Key;
    struct Map { const char* name; Key key; std::uint32_t modifiers; };
    static const Map map[] = {
        {"deleteBackward:", Key::backspace, 0}, {"deleteForward:", Key::del, 0},
        {"moveLeft:", Key::left, 0}, {"moveRight:", Key::right, 0}, {"moveUp:", Key::up, 0}, {"moveDown:", Key::down, 0},
        {"moveLeftAndModifySelection:", Key::left, dr::ui::shift}, {"moveRightAndModifySelection:", Key::right, dr::ui::shift},
        {"moveUpAndModifySelection:", Key::up, dr::ui::shift}, {"moveDownAndModifySelection:", Key::down, dr::ui::shift},
        {"moveWordLeft:", Key::left, dr::ui::option}, {"moveWordRight:", Key::right, dr::ui::option},
        {"moveToBeginningOfLine:", Key::home, 0}, {"moveToLeftEndOfLine:", Key::home, 0}, {"scrollToBeginningOfDocument:", Key::home, 0},
        {"moveToEndOfLine:", Key::end, 0}, {"moveToRightEndOfLine:", Key::end, 0}, {"scrollToEndOfDocument:", Key::end, 0},
        {"scrollPageUp:", Key::pageUp, 0}, {"scrollPageDown:", Key::pageDown, 0},
        {"insertNewline:", Key::enter, 0}, {"insertLineBreak:", Key::enter, 0}, {"insertNewlineIgnoringFieldEditor:", Key::enter, 0},
        {"insertTab:", Key::tab, 0}, {"insertBacktab:", Key::tab, dr::ui::shift}, {"cancelOperation:", Key::escape, 0},
    };
    for (const Map& m : map) if (!std::strcmp(sel_getName(selector), m.name)) { client->key(m.key, m.modifiers); return; }
}
@end

namespace dr::plugin {
namespace {

// DR_IME_TEST: keys through NSApp, then the calls an input method makes for a composition and its commit.
void selfTest(DRTextInputView* view) {
    auto after = [](double seconds, void (^block)(void)) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, int64_t(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), block);
    };
    static bool done = false;
    if (std::exchange(done, true)) return;
    [view retain];
    after(0.2, ^{
        for (NSString* c in @[ @"a", @"b" ]) for (NSEventType type : {NSEventTypeKeyDown, NSEventTypeKeyUp})
            [NSApp postEvent:[NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:view.window.windowNumber context:nil
                characters:c charactersIgnoringModifiers:c isARepeat:NO keyCode:[c isEqualToString:@"a"] ? 0 : 11] atStart:NO];
    });
    after(0.6, ^{ if (view->client) [view setMarkedText:@"にほん" selectedRange:NSMakeRange(3, 0) replacementRange:NSMakeRange(NSNotFound, 0)]; });
    after(1.2, ^{
        NSRect r = [view firstRectForCharacterRange:NSMakeRange(0, 0) actualRange:nullptr];
        if (tracing()) std::fprintf(stderr, "DR ime caret %.0f,%.0f %.0fx%.0f\n", r.origin.x, r.origin.y, r.size.width, r.size.height);
        if (view->client) [view insertText:@"日本" replacementRange:NSMakeRange(NSNotFound, 0)];
        [view release];
    });
}

class MacTextInput final : public TextInput {
public:
    ~MacTextInput() override { end(); [view_ release]; }
    bool begin(TextInputClient& client, const Rect& area) override {
        @autoreleasepool {
            if (active()) { view_->area = area; return true; }
            [view_ release];
            view_ = nil;
            NSWindow* window = NSApp.keyWindow;
            NSView* content = window.contentView;
            if (!content) return false;
            NSPoint inside = NSMakePoint(area.x + 1, area.y + 1);
            if (!content.isFlipped) inside.y = content.bounds.size.height - inside.y;
            view_ = [[DRTextInputView alloc] initWithFrame:NSMakeRect(0, 0, 1, 1)];
            view_->client = &client;              // set first: becoming first responder may already send area events
            view_->area = area;
            view_->previous = window.firstResponder;
            view_->target = [content hitTest:[content convertPoint:inside toView:content.superview]];
            if (!view_->target) view_->target = content;
            [content addSubview:view_];
            if (![window makeFirstResponder:view_]) { view_->client = nullptr; [view_ removeFromSuperview]; return false; }
            if (tracing()) std::fprintf(stderr, "DR text input begins\n");
            if (std::getenv("DR_IME_TEST")) selfTest(view_);
            return true;
        }
    }
    void end() override {
        @autoreleasepool {
            if (!active()) return;
            view_->client = nullptr;
            NSWindow* window = view_.window;
            if (window && window.firstResponder == view_) {
                NSResponder* p = view_->previous;
                BOOL restored = [p isKindOfClass:NSView.class] && [(NSView*)p window] == window && [window makeFirstResponder:p];
                if (!restored) [window makeFirstResponder:nil];
            }
            [view_->target setNeedsDisplay:YES];
            [view_ removeFromSuperview];
            if (tracing()) std::fprintf(stderr, "DR text input ends\n");
        }
    }
    bool active() const override { return view_ && view_->client; }
    bool ownsFocus() const override { return active(); }
private:
    DRTextInputView* view_ = nil;
};
}  // namespace

std::unique_ptr<TextInput> TextInput::create() { return std::make_unique<MacTextInput>(); }

}  // namespace dr::plugin
