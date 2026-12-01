#include "RearCameraFrame.h"

#include <CoreVideo/CoreVideo.h>
#include <limits.h>

static uint16_t raw10(const uint8_t *group, unsigned index)
{
    return (uint16_t)((group[index] << 2) | ((group[4] >> (2 * index)) & 3u));
}

static uint8_t displayComponent(uint16_t value, uint16_t blackLevel)
{
    if (value <= blackLevel) return 0;
    const unsigned range = 1023u - blackLevel;
    return (uint8_t)(((value - blackLevel) * 255u + range / 2u) / range);
}

static void render(const uint8_t *source, size_t sourceStride, uint8_t *output,
                   size_t outputStride, size_t width, size_t height, uint16_t blackLevel)
{
    for (size_t row = 0; row < height; row += 2) {
        const uint8_t *rg = source + row * sourceStride;
        const uint8_t *gb = rg + sourceStride;
        uint8_t *pixel = output + (row / 2) * outputStride;
        for (size_t column = 0; column < width; column += 4, rg += 5, gb += 5) {
            for (unsigned index = 0; index < 4; index += 2, pixel += 4) {
                const uint16_t green = (uint16_t)((raw10(rg, index + 1) + raw10(gb, index) + 1) / 2);
                pixel[0] = displayComponent(raw10(gb, index + 1), blackLevel);
                pixel[1] = displayComponent(green, blackLevel);
                pixel[2] = displayComponent(raw10(rg, index), blackLevel);
                pixel[3] = UINT8_MAX;
            }
        }
    }
}

OSStatus Tb710fuRearCameraMakeSample(const uint8_t *source, size_t sourceBytes,
                                    size_t width, size_t height, size_t sourceStride,
                                    uint16_t blackLevel, CMTime pts, CMTime duration,
                                    CMSampleBufferRef *sample)
{
    if (!sample) return kCVReturnInvalidArgument;
    *sample = NULL;
    if (!source || width < 4 || width % 4 || height < 2 || height % 2 ||
        width > INT32_MAX || height > INT32_MAX || width / 4 > SIZE_MAX / 5 ||
        blackLevel >= 1023 || !CMTIME_IS_NUMERIC(pts) ||
        !CMTIME_IS_NUMERIC(duration) || duration.value <= 0)
        return kCVReturnInvalidArgument;

    const size_t rowBytes = (width / 4) * 5;
    if (sourceStride < rowBytes || (height - 1) > (SIZE_MAX - rowBytes) / sourceStride ||
        sourceBytes < (height - 1) * sourceStride + rowBytes)
        return kCVReturnInvalidArgument;

    CVPixelBufferRef image = NULL;
    OSStatus status = CVPixelBufferCreate(kCFAllocatorDefault, width / 2, height / 2,
                                          kCVPixelFormatType_32BGRA, NULL, &image);
    if (status != kCVReturnSuccess) return status;
    status = CVPixelBufferLockBaseAddress(image, 0);
    if (status != kCVReturnSuccess) {
        CVPixelBufferRelease(image);
        return status;
    }
    render(source, sourceStride, CVPixelBufferGetBaseAddress(image),
           CVPixelBufferGetBytesPerRow(image), width, height, blackLevel);
    CVPixelBufferUnlockBaseAddress(image, 0);

    CMVideoFormatDescriptionRef format = NULL;
    status = CMVideoFormatDescriptionCreateForImageBuffer(kCFAllocatorDefault, image, &format);
    if (!status) {
        const CMSampleTimingInfo timing = {duration, pts, kCMTimeInvalid};
        status = CMSampleBufferCreateReadyWithImageBuffer(kCFAllocatorDefault, image, format, &timing, sample);
        CFRelease(format);
    }
    CVPixelBufferRelease(image);
    return status;
}
