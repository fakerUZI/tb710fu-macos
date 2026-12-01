#include "RearCameraFrame.h"

#include <assert.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    // Four sensor pixels per row. Three padding bytes follow each stored row.
    // Sensor quads are (R,G / G,B), in order from left to right.
    const uint8_t data[] = {255, 127, 0, 128, 15, 255, 255, 255, 127, 0, 128, 255, 192};
    CMSampleBufferRef sample = NULL;
    const CMTime pts = CMTimeMake(5, 30), duration = CMTimeMake(1, 30);
    assert(!Tb710fuRearCameraMakeSample(data, sizeof(data), 4, 2, 8, 0, pts, duration, &sample));
    assert(sample && CMSampleBufferDataIsReady(sample));
    assert(CMTimeCompare(CMSampleBufferGetPresentationTimeStamp(sample), pts) == 0);
    assert(CMTimeCompare(CMSampleBufferGetDuration(sample), duration) == 0);
    CVPixelBufferRef image = CMSampleBufferGetImageBuffer(sample);
    assert(CVPixelBufferGetWidth(image) == 2 && CVPixelBufferGetHeight(image) == 1);
    assert(!CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly));
    const uint8_t *pixels = CVPixelBufferGetBaseAddress(image);
    assert(pixels[0] == 0 && pixels[1] == 127 && pixels[2] == 255 && pixels[3] == 255);
    assert(pixels[4] == 255 && pixels[5] == 128 && pixels[6] == 0 && pixels[7] == 255);
    assert(!CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly));
    CFRelease(sample);

    assert(Tb710fuRearCameraMakeSample(data, 12, 4, 2, 8, 0, pts, duration, &sample));
    assert(!sample);
    assert(Tb710fuRearCameraMakeSample(data, sizeof(data), 4, 2, 4, 0, pts, duration, &sample));
    assert(Tb710fuRearCameraMakeSample(data, sizeof(data), 4, 2, SIZE_MAX, 0, pts, duration, &sample));
    assert(Tb710fuRearCameraMakeSample(data, sizeof(data), 4, 2, 8, 1023, pts, duration, &sample));
    assert(Tb710fuRearCameraMakeSample(data, sizeof(data), 4, 2, 8, 0, kCMTimeInvalid, duration, &sample));
    const size_t fullWidth = 4208, fullHeight = 3120, paddedStride = 5376;
    const size_t fullBytes = paddedStride * fullHeight;
    uint8_t *fullFrame = calloc(1, fullBytes);
    assert(fullFrame);
    assert(!Tb710fuRearCameraMakeSample(fullFrame, fullBytes, fullWidth, fullHeight,
                                        paddedStride, 64, pts, duration, &sample));
    free(fullFrame);
    image = CMSampleBufferGetImageBuffer(sample);
    assert(CVPixelBufferGetWidth(image) == 2104 && CVPixelBufferGetHeight(image) == 1560);
    assert(CVPixelBufferGetPixelFormatType(image) == kCVPixelFormatType_32BGRA);
    assert(!CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly));
    const size_t stride = CVPixelBufferGetBytesPerRow(image);
    pixels = (const uint8_t *)CVPixelBufferGetBaseAddress(image) + 1559 * stride + 2103 * 4;
    assert(pixels[0] == 0 && pixels[1] == 0 && pixels[2] == 0 && pixels[3] == 255);
    assert(!CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly));
    CFRelease(sample);
    puts("TB710FU RGGB10 to Core Media frame checks passed");
}
