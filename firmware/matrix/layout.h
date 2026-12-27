#ifndef DC_LAYOUT_H
#define DC_LAYOUT_H
#include "geometry.h"
#include <stdint.h>

// Matrix coordinates measured by single-key trials. 0 = not a boot keyboard
// usage (including Fn).
static const uint8_t usage[NCOLS][6] = {
    {0, 53, 43, 57, 225, 224}, {41, 30, 20, 4, 29, 227}, {58, 31, 26, 22, 27, 226},
    {59, 32, 8, 7, 6, 0},      {60, 33, 21, 9, 25, 0},   {61, 34, 23, 10, 5, 44},
    {62, 35, 28, 11, 17, 0},   {63, 36, 24, 13, 16, 0},  {64, 37, 12, 14, 54, 0},
    {65, 38, 18, 15, 55, 230}, {66, 39, 19, 51, 56, 0},  {67, 45, 47, 52, 0, 101},
    {68, 46, 48, 0, 229, 228}, {69, 42, 49, 40, 0, 82},  {70, 73, 76, 0, 0, 80},
    {71, 74, 77, 0, 0, 81},    {72, 75, 78, 0, 0, 79}};

static const uint8_t masks[NCOLS] = {129, 128, 128, 160, 160, 128, 160, 160, 160,
                                     128, 128, 144, 136, 144, 136, 136, 152};

static const uint8_t fn_mask[NCOLS] = {4, 33, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 33, 39, 39, 39};

static const uint8_t consumer_bit[12] = {16, 3, 6, 5, 4, 2, 0, 1, 20, 8, 18, 11};
#endif
