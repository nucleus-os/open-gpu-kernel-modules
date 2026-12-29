/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_RASTER_H
#define NUCLEUS_RASTER_H

/* Validated raster timings count from VSYNC. Sample after line zero
 * where possible, always inside the inclusive blank interval. */
static inline unsigned int nvNucleusTriggerLine(unsigned int blankEnd)
{
    return blankEnd ? 1 : 0;
}

/* Preserve NVKMS truncation per line. Horizontal total is 16 bits. */
static inline unsigned long long nvNucleusActiveOffset(
    unsigned int blankEnd, unsigned int trigger, unsigned int horizontal,
    unsigned long long pixelHz)
{
    return (blankEnd + 1 - trigger) * (horizontal * 1000000000ULL / pixelHz);
}

#endif
