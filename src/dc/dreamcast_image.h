#pragma once

#include <stdbool.h>
#include <stdint.h>

bool dc_load_bin_5551(const char* path, int frame, uint16_t** out_pixels, int* out_w, int* out_h);