## changelog
### Next (in progress)
- **Changed (b24, the voices' filter):** the MULTI FILTER does its work with about 40 % fewer instructions, and every sound stays the same, bit for bit. The number of notes a sound gets does not change yet: the note limit follows once the filter's cost is measured on the unit.
## roadmap
### CPU and audio engine
- **The filter's charge (`BD_F12` 89, `BD_F24` 123, b24):** filter 1 with the voice chain around it runs 41 to 44 % fewer instructions a voice in a steady low-pass or band-pass (nearly every filter block of the factory sounds), 33 to 38 % fewer when the voice is loud enough for the soft knee, 26 to 33 % fewer in a high-pass, while MODE moves or in a MORPH from 12 to 24 dB. Counted in the unit's machine code, not timed. The charge stays until the unit has read one more filtered note against the same note with the filter open; then more notes for the sounds the note limit holds back.
