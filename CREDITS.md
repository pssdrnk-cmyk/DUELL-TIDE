# Credits

**TIDE**<br>
**by pssdrnk**<br>
**Built on DUELL (OSCILL/R) and Felucca (Hügelton Instruments), GPL-3.0.**

The base it is built on, DUELL (**MultiMorphing Bitimbral Synthesizer**, by **OSCILL/R**):

Thank you. Each line names the source, the link, the licence and what DUELL uses. The same list, with the exact files, is in [NOTICE.md](NOTICE.md) and [felucca-base/LICENSING.md](felucca-base/LICENSING.md). DUELL itself is GPL-3.0-only.

**This fork**
- **TIDE** (AUTO TIDE, TIDE SETTINGS, the added sounds and patterns, and the fixes listed in the [README](README.md)) by **pssdrnk**, <https://github.com/pssdrnk-cmyk/DUELL-TIDE>. TIDE is a fork of DUELL 1.1 and is not made or endorsed by OSCILL/R.

**The base**
- **DUELL** 1.1 by **OSCILL/R**, <https://github.com/oscillr/DUELL>, GPL-3.0-only.
- **Felucca** by Leo Kuroshita (@kurogedelic), Hügelton Instruments, <https://github.com/hugelton/Felucca>, GPL-3.0. DUELL is a modified version of it.

**An idea that came into TIDE**
- **PEAK** by **ArchivOne**, <https://github.com/infoarchivio01-cpu/peak-fm1>, MPL-2.0. Listening to what its demos do pointed at ten roles TIDE's sound list had empty (1.4.0-b26). No code and no patch of it is used.

**Ideas and code that came into DUELL**
- **Velo** (fm1-velocity) by **Charles Vestal**, <https://github.com/charlesvestal/fm1-velocity>, GPL-3.0-only. The method of key velocity and aftertouch (KEY SENSE). The code is written again for DUELL; none is copied.
- **JIANT** by juanjiant-bit, <https://github.com/juanjiant-bit/JIANT>, GPL-3.0. The SHIM and RESO reverbs.
- **NYMA**, **Shorelines** and **Quietude** (FM-1 firmwares), GPL-3.0-only: how rain, gusts of wind and night insects are put together (near drops, far drops and a wash; faster up than down, one gust in four a real one; gated tones between 4 and 5.5 kHz with rests). ATMOS's scenes RAIN, WIND and INSECTS (`at_air.c`) are written new after that; no code copied.
- **CHOMPI Club**, <https://github.com/CHOMPI-Club/CHOMPI>, MIT. The idea of the PLATE reverb (Emilie Gillet's plate reverb, rewritten as integer code) and of the RAND and OCT+ delay modes; no code copied. The name and logo of CHOMPI are not used.
- **Emilie Gillet** (Mutable Instruments), <https://github.com/pichenettes/eurorack>, MIT. Rings and Clouds reverb design, and Rings' sympathetic strings (PHYS engine).
- **DaisySP** by Electrosmith, <https://github.com/electro-smith/DaisySP>, MIT. The PHYS engine's modal and string models.
- **msfa** from **Dexed** by Google Inc. and Pascal Gauthier, <https://github.com/asb2m10/dexed>, Apache-2.0. The FM6 engine's synthesis.
- **CrispyZebra** by Leo Kuroshita (Hügelton Instruments), <https://github.com/hugelton/CrispyZebra>, GPL-3.0. The oscillator of the PHASE engine (a C port; cut in TIDE b22: its sounds play on WAVE, and releases before it contain it).
- **klattsch** by Tony Gies, <https://github.com/tgies/klattsch>, MIT. A design reference for the VOICE engine (cut in TIDE b22: its sounds play on WAVE); no code copied.
- **aquanodemusic** (Aquanode Soundscapes), <https://github.com/aquanodemusic/aquanode-soundscapes>, CC0 1.0. One FM bass voice (the sound FM BASS 2).
- **Igor Pavlov** (7-Zip, LZMA), public domain. The LZMA decoder in `ramplace.c` is written after his `LzmaSpec.cpp`; no credit is required, it is given.
- **J. W. Cooley and J. W. Tukey** (the fast Fourier transform, 1965) and the wavetable file convention of **Xfer Serum**, also used by Vital and Surge: ideas for the WAVE user tables; no code of anyone else.

**Fonts, icons and the packages**
- **Inter Tight** by The Inter Project Authors, SIL OFL 1.1. The text of the update screen.
- Barlow Semi Condensed (Jeremy Tribby), SIL Open Font License 1.1
- **Fukiai** icon font by Hügelton Instruments, <https://github.com/hugelton/Fukiai>, MIT.
- **JieLi AC79 SDK** by JieLi Technology, Apache-2.0: three unmodified files inside every firmware package.


The DUELL logo and artwork are the work of OSCILL/R and are not part of the GPL licence. DUELL is not affiliated with M-VAVE.
