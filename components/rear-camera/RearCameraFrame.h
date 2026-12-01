#pragma once

#include <CoreMedia/CoreMedia.h>
#include <stddef.h>
#include <stdint.h>

// Convert a packed MIPI RGGB10 frame into a half-resolution BGRA sample.
// Each output pixel bins one Bayer quad. The caller owns the returned sample.
OSStatus Tb710fuRearCameraMakeSample(const uint8_t *source, size_t sourceBytes,
                                    size_t width, size_t height, size_t sourceStride,
                                    uint16_t blackLevel, CMTime pts, CMTime duration,
                                    CMSampleBufferRef *sample);
