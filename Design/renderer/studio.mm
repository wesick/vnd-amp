// Reads jobs from stdin, one per line:
//   <scene 0 amp|1 pedals> <variant 0-12> <angle deg> <glow> <width> <height> <samples> <out.jpg|png>
// Arguments: studio.metal vandal-logo.png
#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#import <Metal/Metal.h>
#include <vector>
#include <cmath>
#include <iostream>
#include <map>
#include <string>

struct Params { uint32_t width, height, sample, pointers; float glow, angle, clampTo; float pad; };

static const int PW = 6144, PH = 1024;

// Small, quiet lettering
static std::vector<uint8_t> makeFrontPrint(int variant)
{
    std::vector<uint8_t> px(PW * PH, 0);
    CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
    CGContextRef c = CGBitmapContextCreate(px.data(), PW, PH, 8, PW, gray, kCGImageAlphaNone);
    CGContextScaleCTM(c, PW / 12.0, PH / 2.0); CGContextTranslateCTM(c, 6, 2.2);
    CGContextSetGrayFillColor(c, 1, 1); CGContextSetGrayStrokeColor(c, 1, 1);
    auto text = [&](NSString* s, double x, double y, double size)
    {
        NSFont* f = [NSFont fontWithName:@"AvenirNext-DemiBold" size:size];
        NSAttributedString* a = [[NSAttributedString alloc] initWithString:s attributes:@{ NSFontAttributeName: f, NSKernAttributeName: @(size * .16), (id) kCTForegroundColorFromContextAttributeName: @YES }];
        CTLineRef line = CTLineCreateWithAttributedString((CFAttributedStringRef) a);
        CGContextSetTextPosition(c, x - (CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr) - size * .16) / 2, y); CTLineDraw(line, c); CFRelease(line);
    };
    const bool bass = variant >= 13;
    NSArray* names = bass ? @[ @"GAIN", @"BLEND", @"BASS", @"LO MID", @"HI MID", @"TREBLE", @"DRIVE", @"MASTER" ] : @[ @"GAIN", variant == 4 ? @"BLEND" : @"TIGHT", @"BASS", @"MID", @"TREBLE", @"PRESENCE", @"DEPTH", @"MASTER" ];
    for (int i = 0; i < 8; ++i)
    {
        const double x = (i - 3.5) * 1.10 - .12, y = -1.10;
        text(names[i], x, -1.80, .128);
        for (int k = 0; k <= 10; ++k)
        {
            const double a = (225 - 27.0 * k) * M_PI / 180, r = .44, s = k % 5 == 0 ? .016 : .010;
            CGContextFillEllipseInRect(c, CGRectMake(x + r * cos(a) - s, y + r * sin(a) - s, 2 * s, 2 * s));
        }
    }
    // The V series has its name on the plate, above the input
    NSArray* series = @[ @"CLEAN", @"VRUNCH", @"VARSHAL", @"VEAVY", @"VESA", @"VOLDANO" ];
    NSArray* low = @[ @"CRYSTAL CLARITY", @"PICKER", @"GROWL", @"GRIT N SMASH" ];
    if (bass) text(low[variant - 13], -4.78, -.625, .128);
    else if (variant >= 7) text(series[variant - 7], -4.86, -.665, .172);
    text(@"INPUT", -5.02, -1.80, .128); text(@"POWER", 4.85, -1.80, .128);
    CGContextRelease(c); CGColorSpaceRelease(gray);
    return px;
}

// Back panel (scene 0) or pedals (scene 1): x -6..6, y 2.4..-2.4
static const int QW = 6000, QH = 2400;
static std::vector<uint8_t> makeSecondPrint(int scene, bool bass)
{
    std::vector<uint8_t> px(QW * QH, 0);
    CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
    CGContextRef c = CGBitmapContextCreate(px.data(), QW, QH, 8, QW, gray, kCGImageAlphaNone);
    CGContextScaleCTM(c, QW / 12.0, QH / 4.8); CGContextTranslateCTM(c, 6, 2.4);
    CGContextSetGrayFillColor(c, 1, 1); CGContextSetGrayStrokeColor(c, 1, 1);
    auto text = [&](NSString* s, double x, double y, double size, double kern = .16)
    {
        NSFont* f = [NSFont fontWithName:@"AvenirNext-DemiBold" size:size];
        NSAttributedString* a = [[NSAttributedString alloc] initWithString:s attributes:@{ NSFontAttributeName: f, NSKernAttributeName: @(size * kern), (id) kCTForegroundColorFromContextAttributeName: @YES }];
        CTLineRef line = CTLineCreateWithAttributedString((CFAttributedStringRef) a);
        CGContextSetTextPosition(c, x - (CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr) - size * kern) / 2, y); CTLineDraw(line, c); CFRelease(line);
    };
    auto knob = [&](NSString* s, double x, double y, double r)
    {
        text(s, x, y - r - .43, .125);
        for (int k = 0; k <= 10; ++k)
        {
            const double a = (225 - 27.0 * k) * M_PI / 180, q = r + .13, d = k % 5 == 0 ? .016 : .010;
            CGContextFillEllipseInRect(c, CGRectMake(x + q * cos(a) - d, y + q * sin(a) - d, 2 * d, 2 * d));
        }
    };
    if (scene == 0)
    {
        knob(@"MIC POSITION", 2.72, 1.42, .31); knob(@"MIC DISTANCE", 4.42, 1.42, .31);
        knob(@"LOW CUT", 2.72, .10, .31); knob(@"HIGH CUT", 4.42, .10, .31);
        knob(@"WIDTH", 2.72, -1.22, .31); text(@"CABINET", 4.42, -1.96, .125);
    }
    else if (bass)
    {
        text(@"V-AMP 1000", -4.35, 1.62, .19, .12); text(@"BASS PREAMP", -4.35, 1.20, .10, .12);
        NSArray* rack = @[ @"PRE-AMP", @"BUZZ", @"PUNCH", @"CRUNCH", @"DRIVE", @"LOW", @"HIGH", @"LEVEL" ];
        for (int i = 0; i < 8; ++i) knob(rack[i], -2.95 + .96 * i, 1.50, .30);
        NSArray* dark = @[ @"LEVEL", @"BLEND", @"DRIVE", @"LOW", @"LO MIDS", @"HI MIDS", @"TREBLE" ];
        for (int i = 0; i < 7; ++i) knob(dark[i], -3.3 + 1.1 * i, -.78, .31);
        text(@"DARK V", 0, -.05, .22, .14);
    }
    else
    {
        NSArray* names = @[ @"COMPRESSOR", @"OVERDRIVE", @"DISTORTION", @"ROOM" ];
        const double X[4] { -4.35, -1.45, 1.45, 4.35 }, o = -.10;
        for (int i = 0; i < 4; ++i) text(names[i], X[i], o - 1.18, .215, .10);
        knob(@"AMOUNT", X[0] - .56, o + 1.45, .27); knob(@"ATTACK", X[0] + .56, o + 1.45, .27); knob(@"LEVEL", X[0], o + .26, .27);
        knob(@"DRIVE", X[1] - .56, o + 1.45, .27); knob(@"TONE", X[1] + .56, o + 1.45, .27); knob(@"LEVEL", X[1], o + .26, .27);
        knob(@"DRIVE", X[2] - .56, o + 1.45, .27); knob(@"TONE", X[2] + .56, o + 1.45, .27); knob(@"MID", X[2] - .56, o + .26, .27); knob(@"LEVEL", X[2] + .56, o + .26, .27);
        knob(@"MIX", X[3] - .56, o + 1.30, .31); knob(@"DECAY", X[3] + .56, o + 1.30, .31);
    }
    CGContextRelease(c); CGColorSpaceRelease(gray);
    return px;
}

// Exact euclidean distance (Felzenszwalb), one line
static void edt(const float* f, float* d, int n, int step)
{
    std::vector<int> v(n); std::vector<float> z(n + 1), g(n);
    for (int i = 0; i < n; ++i) g[i] = f[i * step];
    int k = 0; v[0] = 0; z[0] = -1e20f; z[1] = 1e20f;
    for (int q = 1; q < n; ++q)
    {
        auto cross = [&](int p) { return ((g[q] + (float) q * q) - (g[p] + (float) p * p)) / (2.0f * (q - p)); };
        float s = cross(v[k]); while (s <= z[k]) s = cross(v[--k]);
        v[++k] = q; z[k] = s; z[k + 1] = 1e20f;
    }
    k = 0; for (int q = 0; q < n; ++q) { while (z[k + 1] < q) ++k; d[q * step] = (float) (q - v[k]) * (q - v[k]) + g[v[k]]; }
}

static const int BW = 1920, BH = 1600;     // 2.4 x 2.0 units
// Colours in rgb, signed distance to the letters in a
static std::vector<float> makeBadge(NSString* logoPath, bool plain)
{
    std::vector<uint8_t> px(BW * BH * 4, 0);
    CGColorSpaceRef rgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c = CGBitmapContextCreate(px.data(), BW, BH, 8, BW * 4, rgb, kCGImageAlphaPremultipliedLast);
    CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
    CGContextScaleCTM(c, BW / 2.4, BH / 2.0); CGContextTranslateCTM(c, 1.2, 1.0);
    CGContextSetRGBFillColor(c, .8, .8, .8, 1);
    auto text = [&](NSString* s, NSString* font, double y, double size, double kern)
    {
        NSFont* f = [NSFont fontWithName:font size:size]; if (! f) f = [NSFont systemFontOfSize:size];
        NSAttributedString* a = [[NSAttributedString alloc] initWithString:s attributes:@{ NSFontAttributeName: f, NSKernAttributeName: @(size * kern), (id) kCTForegroundColorFromContextAttributeName: @YES }];
        CTLineRef line = CTLineCreateWithAttributedString((CFAttributedStringRef) a);
        CGContextSetTextPosition(c, -(CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr) - size * kern) / 2, y); CTLineDraw(line, c); CFRelease(line);
    };
    if (plain)
    {
        text(@"VND", @"AvenirNext-Medium", -.06, .46, .42);
        text(@"by Vandal", @"AvenirNext-Medium", -.32, .165, .14);
    }
    else
    {
    text(@"VND", @"AvenirNext-Medium", .36, .52, .32);
    text(@"by", @"AvenirNext-Medium", .10, .17, .10);
    NSImage* logo = [[NSImage alloc] initWithContentsOfFile:logoPath];
    CGImageRef full = [logo CGImageForProposedRect:nullptr context:nil hints:nil];
    const double sx = CGImageGetWidth(full) / 1920.0;
    CGImageRef cut = CGImageCreateWithImageInRect(full, CGRectMake(490 * sx, 335 * sx, 960 * sx, 370 * sx));
    const double w = 1.92, h = w * 370 / 960;
    CGContextDrawImage(c, CGRectMake(-w / 2, -.10 - h, w, h), cut);
    }

    std::vector<float> in(BW * BH), out(BW * BH), a(BW * BH), b(BW * BH), res(BW * BH * 4);
    for (int i = 0; i < BW * BH; ++i)
    {
        const float al = px[i * 4 + 3] / 255.0f;
        const bool white = px[i * 4] > 235 && px[i * 4 + 1] > 235 && px[i * 4 + 2] > 235;      // logo on white paper
        const bool on = al > .5f && ! white;
        in[i] = on ? 0 : 1e12f; out[i] = on ? 1e12f : 0;
        for (int k = 0; k < 3; ++k) res[i * 4 + k] = al > .01f ? std::pow(std::min(1.0f, px[i * 4 + k] / 255.0f / al), 2.2f) : 0;
    }
    for (auto* f : { &in, &out })
    {
        for (int x = 0; x < BW; ++x) edt(&(*f)[x], &a[x], BH, BW);
        for (int y = 0; y < BH; ++y) edt(&a[y * BW], &b[y * BW], BW, 1);
        *f = b;
    }
    for (int i = 0; i < BW * BH; ++i) res[i * 4 + 3] = (std::sqrt(in[i]) - std::sqrt(out[i])) * (2.4f / BW);
    // Slightly rounded: takes the pixel steps out of the edge
    for (int pass = 0; pass < 2; ++pass)
    {
        std::vector<float> s(BW * BH); for (int i = 0; i < BW * BH; ++i) s[i] = res[i * 4 + 3];
        for (int y = 2; y < BH - 2; ++y) for (int x = 2; x < BW - 2; ++x)
        { float q = 0; for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) q += s[(y + j) * BW + x + i]; res[(y * BW + x) * 4 + 3] = q / 25; }
    }
    return res;
}

int main(int argc, char** argv)
{
    id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
    id<MTLCommandQueue> queue = [dev newCommandQueue];
    NSError* err = nil;
    NSString* src = [NSString stringWithContentsOfFile:[NSString stringWithUTF8String:argv[1]] encoding:NSUTF8StringEncoding error:&err];

    const auto texture = [&](MTLPixelFormat f, int w, int h, const void* data, int row)
    {
        MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:f width:w height:h mipmapped:NO];
        id<MTLTexture> t = [dev newTextureWithDescriptor:d];
        [t replaceRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0 withBytes:data bytesPerRow:row];
        return t;
    };
    id<MTLTexture> badges[2];      // the Vandal logo, and the plain plaque of the studio series
    for (int i = 0; i < 2; ++i) { const auto art = makeBadge([NSString stringWithUTF8String:argv[2]], i == 1); badges[i] = texture(MTLPixelFormatRGBA32Float, BW, BH, art.data(), BW * 16); }
    std::map<int, id<MTLComputePipelineState>> pipes; std::map<int, id<MTLTexture>> fronts, seconds;

    int scene, variant, W, H, N; float angle, glow; std::string file;
    while (std::cin >> scene >> variant >> angle >> glow >> W >> H >> N >> file)
        @autoreleasepool
        {
            const bool grey = scene == 0 && angle == 180;      // the back of the amp: no room, plain grey paper
            auto& pipe = pipes[(grey ? 1000 : 0) + scene * 100 + variant];
            static const int room[4] = { 10, 9, 7, 12 };
            if (! pipe)
            {
                NSString* code = variant >= 13 ? [NSString stringWithFormat:@"#define SCENE %d\n#define VARIANT %d\n#define BASSAMP %d\n%@", scene, room[variant - 13], variant - 13, src]
                                              : [NSString stringWithFormat:@"#define SCENE %d\n#define VARIANT %d\n%@", scene, variant, src];
                if (grey) code = [@"#define GREY\n" stringByAppendingString:code];
                id<MTLLibrary> lib = [dev newLibraryWithSource:code options:nil error:&err];
                if (! lib) { NSLog(@"%@", err); return 1; }
                pipe = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"render"] error:&err];
                if (! pipe) { NSLog(@"%@", err); return 1; }
            }
            if (! fronts[variant]) { const auto p = makeFrontPrint(variant); fronts[variant] = texture(MTLPixelFormatR8Unorm, PW, PH, p.data(), PW); }
            const int sk = scene * 2 + (variant >= 13);
            if (! seconds[sk]) { const auto p = makeSecondPrint(scene, variant >= 13); seconds[sk] = texture(MTLPixelFormatR8Unorm, QW, QH, p.data(), QW); }

            MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:W height:H mipmapped:NO];
            td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite; td.storageMode = MTLStorageModeShared;
            id<MTLTexture> acc = [dev newTextureWithDescriptor:td];
            for (int s = 0; s < N; ++s)
            {
                // Open shutter while turning: every sample sees the amp a little further round. Same easing as the plugin
                const double part = std::fmod(angle, 180.0) / 180.0, shutter = 12 * std::sqrt(std::max(0.0, std::sin(M_PI * part)));
                const double now = part < 1e-6 ? angle : angle + shutter * (std::fmod(.5 + s * .6180339887, 1.0) - .5);
                Params p { (uint32_t) W, (uint32_t) H, (uint32_t) s, 0, glow, (float) (now * M_PI / 180), W < 1200 ? 2.6f : 6.0f, 0 };
                id<MTLCommandBuffer> cb = [queue commandBuffer];
                id<MTLComputeCommandEncoder> e = [cb computeCommandEncoder];
                [e setComputePipelineState:pipe]; [e setTexture:acc atIndex:0]; [e setTexture:fronts[variant] atIndex:1];
                [e setTexture:badges[variant >= 13 || variant == 7 || variant == 9 || variant == 10 || variant == 12] atIndex:2]; [e setTexture:seconds[sk] atIndex:3]; [e setBytes:&p length:sizeof p atIndex:0];
                [e dispatchThreads:MTLSizeMake(W, H, 1) threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
                [e endEncoding]; [cb commit];
                if (s % 4 == 3 || s == N - 1) { [cb waitUntilCompleted]; if (cb.error) { NSLog(@"%@", cb.error); return 1; } }
            }
        std::vector<float> f(W * H * 4);
        [acc getBytes:f.data() bytesPerRow:W * 16 fromRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0];
        for (int i = 0; i < W * H; ++i) for (int c = 0; c < 3; ++c) f[i * 4 + c] /= f[i * 4 + 3];

        // Lens bloom around the hot parts
        std::vector<float> b(W * H * 3), t(W * H * 3);
        for (int i = 0; i < W * H; ++i) for (int c = 0; c < 3; ++c) b[i * 3 + c] = std::max(0.0f, f[i * 4 + c] - 1.2f);
        const int R = std::max(2, W / 110);
        for (int pass = 0; pass < 3; ++pass)
            for (int axis = 0; axis < 2; ++axis)
            {
                const int n = axis ? H : W, lines = axis ? W : H, step = axis ? W * 3 : 3, ls = axis ? 3 : W * 3;
                for (int l = 0; l < lines; ++l) for (int c = 0; c < 3; ++c)
                {
                    double sum = 0; const float* in = &b[l * ls + c]; float* out = &t[l * ls + c];
                    for (int k = -R; k < n; ++k) { if (k + R < n) sum += in[(k + R) * step]; if (k - R - 1 >= 0) sum -= in[(k - R - 1) * step]; if (k >= 0) out[k * step] = (float) (sum / (2 * R + 1)); }
                }
                b.swap(t);
            }
        std::vector<uint8_t> out(W * H * 4, 255);
        for (int i = 0; i < W * H; ++i)
            for (int c = 0; c < 3; ++c)
            {
                double x = (f[i * 4 + c] + .42 * b[i * 3 + c]) * 1.0;
                x = x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14);
                x = std::pow(std::min(1.0, std::max(0.0, x)), 1 / 2.2);
                x = .82 * x + .18 * x * x * (3 - 2 * x) * 1.06 - .012 * (1 - x);      // a little print contrast
                x = std::min(1.0, std::max(0.0, x));
                out[i * 4 + c] = (uint8_t) std::lround(255 * x);
            }
        CGColorSpaceRef rgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef cx = CGBitmapContextCreate(out.data(), W, H, 8, W * 4, rgb, kCGImageAlphaNoneSkipLast);
        CGImageRef img = CGBitmapContextCreateImage(cx);
        NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithCGImage:img];
        const bool jpg = file.size() > 4 && file.substr(file.size() - 4) == ".jpg";
        [[rep representationUsingType:(jpg ? NSBitmapImageFileTypeJPEG : NSBitmapImageFileTypePNG) properties:@{ NSImageCompressionFactor: @(W > 1200 ? .90 : .80) }]
            writeToFile:[NSString stringWithUTF8String:file.c_str()] atomically:YES];
        CGImageRelease(img); CGContextRelease(cx); CGColorSpaceRelease(rgb);
        }
    return 0;
}
