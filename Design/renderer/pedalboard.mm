// The three guitar pedals. clang++ -std=c++17 -O2 -fobjc-arc pedalboard.mm -framework Cocoa -framework Metal -framework CoreText -o /tmp/pedalboard
// /tmp/pedalboard 1800 925 500 ../../Assets/pedalboard.jpg 7     (lamps on; 0 instead of 7: lamps off, pedalboardoff.jpg)
#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#import <Metal/Metal.h>
#include <vector>
#include <cmath>
#include <string>
struct Params { uint32_t width, height, sample, on; };
static const int PW = 3600, PH = 1850;
static std::vector<uint8_t> lettering()
{
    std::vector<uint8_t> px(PW * PH, 0);
    CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
    CGContextRef c = CGBitmapContextCreate(px.data(), PW, PH, 8, PW, gray, kCGImageAlphaNone);
    CGContextScaleCTM(c, PW / 13.4, PH / 6.886111); CGContextTranslateCTM(c, 6.7, 3.443056);
    CGContextSetGrayFillColor(c, 1, 1);
    auto text = [&](NSString* s, double x, double y, double size, NSString* font, double kern)
    {
        NSFont* f = [NSFont fontWithName:font size:size];
        NSAttributedString* a = [[NSAttributedString alloc] initWithString:s attributes:@{ NSFontAttributeName: f, NSKernAttributeName: @(size * kern), (id) kCTForegroundColorFromContextAttributeName: @YES }];
        CTLineRef line = CTLineCreateWithAttributedString((CFAttributedStringRef) a);
        CGContextSetTextPosition(c, x - (CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr) - size * kern) / 2, y); CTLineDraw(line, c); CFRelease(line);
    };
    auto ticks = [&](double x, double y, double r)
    {
        for (int k = 0; k <= 10; ++k)
        {
            const double a = (225 - 27.0 * k) * M_PI / 180, d = k % 5 == 0 ? .022 : .014;
            CGContextFillEllipseInRect(c, CGRectMake(x + r * cos(a) - d, y + r * sin(a) - d, 2 * d, 2 * d));
        }
    };
    NSString* m = @"AvenirNext-DemiBold"; NSString* b = @"AvenirNext-Bold";
    const double ox = -4.22, oy = -.18, dx = -.66, dy = -.10, rx = 3.60, ry = -.02;
    ticks(ox - .62, oy + 1.22, .50); ticks(ox + .62, oy + 1.22, .50); ticks(ox, oy + .40, .41);
    text(@"DRIVE", ox - .70, oy + .66, .125, m, .18); text(@"TONE", ox + .70, oy + .66, .125, m, .18); text(@"LEVEL", ox, oy - .05, .12, m, .18);
    text(@"OVERDRIVE", ox, oy - .57, .24, b, .22); text(@"VND", ox, oy - .77, .11, m, .50);
    ticks(dx - .78, dy + 1.36, .55); ticks(dx + .78, dy + 1.36, .55); ticks(dx, dy + .58, .45);
    text(@"TIME", dx - .90, dy + .76, .13, m, .20); text(@"MIX", dx + .90, dy + .76, .13, m, .20); text(@"FEEDBACK", dx, dy + .07, .11, m, .18);
    text(@"DELAY", dx, dy - .72, .30, b, .34); text(@"VND", dx, dy - .93, .11, m, .50);
    ticks(rx - .92, ry + 1.36, .70); ticks(rx + .92, ry + 1.36, .70);
    text(@"MIX", rx - .92, ry + .625, .15, m, .22); text(@"DECAY", rx + .92, ry + .625, .15, m, .22);
    text(@"ROOM", rx, ry - .99, .36, b, .40); text(@"VND", rx, ry - 1.17, .12, m, .50);
    CGContextRelease(c); CGColorSpaceRelease(gray);
    return px;
}
int main(int argc, char** argv)
{
    id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
    id<MTLCommandQueue> queue = [dev newCommandQueue];
    NSError* err = nil;
    NSString* code = [NSString stringWithContentsOfFile:@"pedalboard.metal" encoding:NSUTF8StringEncoding error:&err];
    id<MTLLibrary> lib = [dev newLibraryWithSource:code options:nil error:&err];
    if (! lib) { NSLog(@"%@", err); return 1; }
    id<MTLComputePipelineState> pipe = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"render"] error:&err];
    const int W = atoi(argv[1]), H = atoi(argv[2]), N = atoi(argv[3]); const std::string file = argv[4];
    const auto words = lettering();
    MTLTextureDescriptor* wd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm width:PW height:PH mipmapped:NO];
    id<MTLTexture> print = [dev newTextureWithDescriptor:wd];
    [print replaceRegion:MTLRegionMake2D(0, 0, PW, PH) mipmapLevel:0 withBytes:words.data() bytesPerRow:PW];
    MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:W height:H mipmapped:NO];
    td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite; td.storageMode = MTLStorageModeShared;
    id<MTLTexture> acc = [dev newTextureWithDescriptor:td];
    for (int s = 0; s < N; ++s)
    @autoreleasepool {
        Params p { (uint32_t) W, (uint32_t) H, (uint32_t) s, argc > 5 ? (uint32_t) atoi(argv[5]) : 7u };
        {
            id<MTLCommandBuffer> cb = [queue commandBuffer];
            id<MTLComputeCommandEncoder> e = [cb computeCommandEncoder];
            [e setComputePipelineState:pipe]; [e setTexture:acc atIndex:0]; [e setTexture:print atIndex:1]; [e setBytes:&p length:sizeof p atIndex:0];
            [e dispatchThreads:MTLSizeMake(W, H, 1) threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
            [e endEncoding]; [cb commit]; [cb waitUntilCompleted];
            if (cb.error) { NSLog(@"%@", cb.error); return 1; }
        }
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
                double x = (f[i * 4 + c] + .30 * b[i * 3 + c]) * 1.0;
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
        [[rep representationUsingType:(jpg ? NSBitmapImageFileTypeJPEG : NSBitmapImageFileTypePNG) properties:@{ NSImageCompressionFactor: @(W > 1200 ? .92 : .80) }]
            writeToFile:[NSString stringWithUTF8String:file.c_str()] atomically:YES];
        CGImageRelease(img);
    return 0;
}
