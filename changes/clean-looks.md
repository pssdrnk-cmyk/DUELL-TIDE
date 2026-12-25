## changelog
### Next (in progress)
- **Changed (clean-up, the pages):**
  - LFO 1 and LFO 2: the four knobs keep their places when SYNC hides RATE. Knob 2 is empty then, SYNC stays on knob 3 and FADE on knob 4.
  - HOME: the saturation knob is called SAT, as on EQ 2/2. It was called DRIVE, like the ANALOG engine's own knob on EDIT 1. CUTOFF shows its unit (Hz, kHz).
  - ARP 2/3 says ARP OFF over the pattern while the arp is off.
  - PARAMETER LOCKS says what the buttons do: OCT+ CLEAR on the first row, EDIT DELETE on a lock. The second row is called QUANTIZE; the first two rows both read ALL.
  - MENU: BUTTON MAP and ERASE DATA say in the bottom line that OCT+ opens them.
  - A message in the header stays longer the longer it is: 0.65 s up to 10 characters as before, about 1 s for 15.
  - NO (OCT-) in a dialog and on the NAME screen says NOT SAVED or CANCELLED, as HOME did.
- **Fixed (clean-up, undo):** OCT- held + PRESETS undoes the last load on AUTO TIDE and TIDE SETTINGS too. It did nothing there.
- **Fixed (clean-up, LFO page):** the wave no longer runs into the word PREVIEW.
