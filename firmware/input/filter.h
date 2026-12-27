#pragma once
// Public 1.0 choices, not a bit mask. Both edges can be set independently.
static inline int filter_ms_valid(unsigned ms) { return ms == 1 || !(ms & ~6u); }
