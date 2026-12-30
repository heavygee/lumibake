# Beat sync test

Does `projectm_set_frame_time` keep visuals on the beat at faster than realtime? Bake a 60 s 1 Hz click track and 60 s of silence through the same locked preset, then phase-fold frame motion (click minus silence) around each click:

```bash
./scripts/metronome-run.sh
python3 ./scripts/metronome-analyze.py
```

Output lands in `/tmp/lumibake-metronome` (`METRONOME_DIR` overrides; export it for both commands). On an RTX 5090 bake host with projectM 4.2, 2026-12-21, 8 random presets:

| Preset | Motion SNR | Peak lag |
| --- | --- | --- |
| nil - Tim Leary's Amazing Waterslide | 58.4 | 67 ms |
| Rovastar & Geiss - Approach (Vectrip Mix) | 57.5 | 0 ms |
| Unchained & Rovastar - Wormhole Pillars | 19.0 | 0 ms |
| Unchained - Goofy Beat Detection | 5.7 | 0 ms |
| Unchained - Beat Demo 2-1 | 5.2 | 0 ms |
| Geiss - Swirlie 2 | 2.6 | 67 ms |
| Unchained & Illusion - Spirit Morph | 1.7 | 67 ms |
| Geiss - Constant Velocity | 1.3 | 0 ms |

SNR is peak over median absolute deviation across the 30 phase bins; under about 4 the preset barely reacts to transients. Peak lag 0 ms means the response lands on the click's own 33 ms frame. Every 60 s bake logged `last_frame_time=59.9667`. The render loop ran 60 s of audio in about 1.0 to 1.5 s.
