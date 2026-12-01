# Vendored sources

| Directory | Upstream | Commit |
|---|---|---|
| jfsw | https://github.com/BSzili/jfsw (branch amiga) | 51255ca44e20bb8540bda1287324b1bb92badb56 |
| jfsw/jfbuild | frank-blood's `third_party/nblood-amiga/jfbuild`: https://github.com/BSzili/jfbuild (branch amiga) 1e5b708c5096071e1ffc379aff40d183bf559cd5 with frank-blood's changes | frank-blood e0e5d18 |
| jfsw/jfaudiolib | frank-blood's `third_party/nblood-amiga/jfaudiolib`: https://github.com/BSzili/jfaudiolib (branch amiga) e424f0e585f7562acdf1e18900b656bd8e86a35d with frank-blood's changes | frank-blood e0e5d18 |
| jfsw/jfmact | frank-blood's `third_party/nblood-amiga/jfmact`: https://github.com/BSzili/jfmact 1f0746a3b9704906669d8aaed2bbb982053a393e | frank-blood e0e5d18 |
| apogee_opl, emu8950 | frank-blood's `third_party/apogee_opl`, `third_party/emu8950` | frank-blood e0e5d18 |

jfsw pins an older jfbuild (e52a00549855a6c3765bb8a286b790255d3419a8, 52
commits behind frank-blood's, none ahead), jfaudiolib
(9350ca53e2aec0ca9315a02e980f7db98a6461ac) and jfmact
(14340ff47f6ef4f39b800b445149a0e780a800a1). Here it builds on frank-blood's
copies instead: the same engine as frank-blood, with the RP2350 work already
in it. Left out of jfsw: `xcode`, `installer`.

Local changes are tracked by this repository's history and listed in
`MODIFICATIONS.md`. As in frank-blood, `NB_SMALL` replaces most `__AMIGA__`
conditionals (small-machine code paths); `__AMIGA__` is kept only where the
code is AmigaOS-specific.
