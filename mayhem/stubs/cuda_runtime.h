// Declaration-only stand-in so host-only sources that merely name cudaStream_t in a
// signature (src/table/vlm/otsl_html.cpp via vlm_table.h) compile without the CUDA toolkit.
// No CUDA symbol is called by any fuzzed code path.
#pragma once
typedef struct CUstream_st *cudaStream_t;
