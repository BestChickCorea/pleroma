/* SPDX-License-Identifier: MPL-2.0 */
/* The engine as a library for tools/generate_corpus.py: the patches are measured as the FM-1 will play them. */
#define PL_TOOLS
#define PL_NO_CORPUS
#include "../app/dsp/pl_engine.c"
static pl_t e;
static pl_mem_t m;
void lib_init(void) { pl_init(&e, &m); }
void lib_render(const micro_patch_t *p, float hz, float *out, uint32_t n) { pl_render_patch(&e, p, hz, 0.15f, 0.3f, out, n); }
uint32_t lib_patch_size(void) { return sizeof(micro_patch_t); }
