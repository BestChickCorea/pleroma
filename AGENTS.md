# Working on Pleroma

- The rules are the FM-1 firmware best practices (BestChickCorea's gist). Compiler: pi32v2-llvm, never JieLi's.
- Hardware only through `base/include/plat.h`. One exception, on purpose: `screen_speed()` in `app/app.c` sets the panel's clock
  with felucca-bsp's own call, because plat.h has none.
- The render: single-precision float, no allocation, no waiting, no flash writes. Per-sample code is `RAM_CODE` and calls only
  RAM code. No 64-bit products.
- A stored struct never changes size or meaning without a new version number and a migration.
- A new parameter goes in `PARAM` (`app/dsp/pl_scene.c`) and on a page in `knob_param` (`app/app.c`). Append it: scenes store them in order.
- `corpus_data.h` and `wave_data.h` are generated. A change to a voice in `pl_engine.c` means running `tools/generate_corpus.py` again.
- Before saying it works: `./build.sh`. Then say what was run, what was only read, and what still needs a real FM-1.
- Never flash a unit or publish a release unless asked for that exact step.
