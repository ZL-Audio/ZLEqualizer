# ZL Equalizer 2

LICENSE and CODE are available at [https://github.com/ZL-Audio/ZLEqualizer](https://github.com/ZL-Audio/ZLEqualizer)

# Changelog

## 1.5.0

### BREAKING CHANGES

- split dynamic threshold controls into `Abs`/`Rel` and `Manual`/`Auto`
  - new bands default to `Abs` and `Auto`
  - `Manual` recalls separate `Abs` and `Rel` thresholds and the saved knee width
  - `Auto` adjusts the threshold and knee width from the side-chain signal, with a shared ±12 dB `Offset` and `Knee %` scaling (0% to 200%, default 100%)
  - older presets and automation for the previous threshold controls need to be reconfigured
- replace `Side Swap` with an independent per-band `Side Stereo Mode`
  - enabling dynamics in the editor copies the band's current stereo mode to the side-chain
  - older sessions, presets, and copied bands default to `Stereo` for the side-chain
  - automation targeting `Side Swap` needs to be remapped to `Side Stereo Mode`
- disable stereo channel selection on mono inputs
  - show a mono icon instead of channel selectors for mono inputs; saved settings and automation resume in stereo
  - on mono tracks, both bands of a saved L/R or M/S split now process the full signal
- adjust the de-cramping algorithm to match analog prototypes more closely
  - most filter structures change slightly; `Parallel` changes significantly
- improve `Flat Tilt` accuracy to match a straight line more closely
  - its response changes slightly at low and high frequencies
- improve `EQ Match` process
  - `EQ Match` becomes much faster; changing the band count now introduces more changes
  - `EQ Match` now remembers settings while the editor stays open
  - `EQ Match` now provides a reset button
- add a new slider style and a new value display style
  - the new styles become default; you can still switch to the old styles via UI Settings - `Other`
- limit the maximum UI font scale to 0.9 to fit the wider dynamic panel

### Bug Fixes

- fix stereo side-chain solo on mono tracks
- fix silence affecting automatic dynamic thresholds
- fix adjusting `Q` and `Slope` with the mouse wheel while dragging on the response curve
- fix `Parallel` filter structure processing inactive channels

### New Features

- add pass scale (`SCALE`) control for `Low Pass` and `High Pass` filters

### Improvements

- improve DSP performance
- improve GUI performance
- reduce memory usage significantly
- update and expand multilingual tooltips

### Others

- adjust filter type popup icon alignment in the floating band panel
- adjust default dynamic target gain direction for near-zero gain bands

## 1.4.2

### Bug Fixes

- fix resetting `Control` and `Other` UI settings
- fix potential crashes when closing the plugin window with the color picker open
- fix automatically keyboard focus grabbing
- fix incorrect display of slider values near zero
- fix incorrect dynamic filter behavior after sample-rate changes

### New Features

- add a piano roll with note snapping and double-click band creation
- add optional frequency, gain, and note readouts
- add input/output peak meters
- add output channel selection: `Stereo`, `Left`, `Right`, `Mid`, and `Side`
- add a `Shift` shortcut to lock/unlock FFT freeze when freeze mode is enabled

### Improvements

- improve dynamic filter and automated filter performance
- improve FFT performance and display stability
- improve automatic FFT freeze behavior

### Others

- raise the minimum supported macOS version to macOS 12

## 1.4.1

### Bug Fixes

- fix Linux combobox & text editor interaction issue

### New Features

- add customized combobox alignment
- add customized FFT quality

### Others

- change the default FFT quality to `Normal` to prevent lags

## 1.4.0

### BREAKING CHANGES

- fix incorrect default/link side-filter type for `Tilt Shelf` and `Flat Tilt`
- fix incorrect fresh rate reported by internal refresh handler
  - you may notice the FFT analyzer decays in a different speed after the fix
  - you may need to re-adjust FFT `Speed` in UI settings

### Bug Fixes

- fix preset folder permission issue on macOS
- fix floating window position when dynamic is ON
- fix solo shortcuts regarding right-click

### New Features

- add `Flat Gain` filter type
- add gain adjustment during solo
  - to fix the gain as zero, press `Ctrl/Command` during right-click dragging
- add FFT decibel scale maximum selection

### Improvements

- improve FFT analyzer precision

### Others

- change filter close button to trash icon

## 1.3.1

### Bug Fixes

- fix unresponsive Linux UI
- fix external side-chain button may not get updated display
- fix potential race condition for FFT collision colour
- fix potential redundant value notification of sliders/buttons/comboboxes
- fix potential lagging caused by UI resizing

### New Features

- add built-in preset manager (very early stage)

### Others

- adjust UI setting panel
    - remove import/export functions
    - add reveal folder button
- adjust combobox UI

## 1.3.0

### BREAKING CHANGES

- raise the upper limit for the modulation speed of filter frequency
- change the `State Variable` filter structure (proposed by Yuriy Ivantsov)
  - now `State Variable` filters will have identical magnitude & phase response compared to `Minimum Phase`, but different modulation/dynamic behavior
- use separate sensitivity controls for sliders/draggers
- change the latency introduced by `Matched Phase`/`Mixed Phase`/`Zero Phase`
  - now they will introduce a constant latency, regardless of whether L/R/M/S are used
  - the response stays the same, the performance gets further improved
- change several keyboard shortcuts
  - now you can adjust the keyboard shortcuts for different actions in `Control` setting panel
  - now the default shortcut for solo status is `Right Click`
  - now the default shortcut for Right-click Panel is `Right Click` + `Alt/Option`

### Bug Fixes

- fix fir correction at Nyquist for cascading filters
- fix potential crash for double-precision mono side-chain
- fix incorrect threshold for relative-on & learning-off dynamic
- fix incorrect RMS dynamic after reset or sample-rate changes
- fix phase-flip getting applied during global bypass
- fix inconsistent high-order peak during static/dynamic
- fix incorrect match FFT interpolation
- fix suboptimal match FFT optimization process
- fix slider value editor display

### Others

- relax window size ratio constraints
- support sample rate down to 10kHz

## 1.2.2

### Bug Fixes

- fix static gain compensation value display
- fix incorrect loudness matching results
- fix potential audio glitches after EQ match
- fix potential crash caused by dynamic `Flat Tilt`

### New Features

- add support filter with freq beyond Nyquist (now freq can go up to 30 kHz under sample rate 44.1/48 kHz)
- add `All Pass` filter type
- add analyzer smoothing choice
- add combobox mouse-wheel control
- add EQ curve dB scale settings (see UI settings)
- add mousewheel control to gain and scale label
- add EQ match dB limit choice
- add two EQ match built-in target curves `Balanced` and `Natural`

### Others

- allow freq note to be entered as lower case

## 1.2.1

### Bug Fixes

- fix the missing FFT frozen feature
- fix collision detection on Windows

### New Features

- add `Flat Tilt` filter type

### Improvements

- improve DSP performance (slightly)
- improve spectrum display

## 1.2.0

### BREAKING CHANGES

- change filter de-cramping method (proposed by Yuriy Ivantsov)
  - the filter of which cutoff freq is near the Nyquist will have slightly different response

### Bug Fixes

- fix dynamic filter might fail to update gain after dynamic is turned off
- fix mouse dragging sensitivity of several sliders

### Improvements

- improve DSP performance
- improve GUI performance

## 1.1.1

### Bug Fixes

- fix grammar mistakes in tooltips
- fix external side-chain configuration for Maschine

### Improvements

- improve dynamic EQ efficiency
- improve GUI performance

### Others

- add LV2 tags
- adjust some pop-up panel background
- change to Windows MSI installer

## 1.1.0

### BREAKING CHANGES

- fix incorrect stereo dynamic handling
  - This fix will correct the previous incorrect stereo dynamic behavior. Please finish your current mixing session before updating if stereo dynamic behavior is used.

### Bug Fixes

- fix incorrect parallel bypass behavior
- fix floating window overlapping issue
- fix displayed values when they are close to zero
- fix incorrect copy/paste from ZL Compressor

### New Features

- add extra dynamic parameters: RMS `Length`, RMS `Mix` and `Smooth`
- add FFT analyzer stereo channel

## 1.0.3

### Bug Fixes

- fix plugin crashes when it does not have UI preset folder permission
- fix incorrect low/high shelf gain when added by double-clicking

## 1.0.2

### Bug Fixes

- fix wrong octave notes
- fix incorrect solo display
- fix incorrect parallel processing in mid/side

### New Features

- add more side-chain filters controls (filter type & filer slope)
- add right-click panel
- add more controls to the floating window
- add more shortcuts
- add UI scaling control
- add EQ Match drawing control

### Improvements

- improve `Matched Phase` and `Mixed Phase` performance
- improve general DSP performance
- improve dynamic processing
- improve FFT analyzer display
- improve EQ Match fitting speed

### Others

- increase frequency maximum value when the sample rate > 44.1 kHz
- remove `RMS` & `Smooth` from dynamic parameters
- remove `Zero Latency` as dynamic won't require extra 1ms latency
- remove `High Quality` as dynamic always stays in high quality
- remove EQ Match `Weight` & fitting algorithm control
- support VST3 parameter context menu
    - In hosts that support this feature, if you right-click on some sliders, a native parameter menu will pop up.
- support VST3/AAX parameter index
    - In hosts that support this feature, hosts can map screen locations to parameters, e.g., Cubase "AI Knob".

## 0.6.2

### Bug Fixes

- fix hang-up when re-open GUI window in some hosts (see #194)

### Improvements

- improve `Matched Phase`, `Mixed Phase`, `Linear Phase` performance

### Others

**WARNING for macOS users**

> There are one x86_64 version (for Intel chips) and one arm64 version (for Apple M chips). Please choose the correct installer.

**WARNING for users who build from source**

> The building instruction has been updated. Please read it carefully.

## 0.6.1

### Bug Fixes

- fix pop-up floating window visibility issues (see #187)
- fix Italiano translations by [pms967](https://github.com/pms967) (already in 0.6.0, I forgot to mention it)
- fix 日本語 translations by [ikumi90s](https://github.com/ikumi90s)

### New Features

- add multi-band target gain/Q changes (see #187)
- add pitch note supports for slider text editors
- add text editor supports for pop-up floating window frequency value

### Improvements

- improve LR/MS mode performance
- improve pop-up floating window performance

### Others

- change top panels look and feel (now the panels are become half transparent when they are not open)

## 0.6.0

### BREAKING CHANGES

- use the new compressor model from ZL Compressor
  - dynamic filters will sound a bit different
  - dynamic filters (especially if under dynamic high-quality mode) become more efficient
  - dynamic filters will produce expected results under extreme knee width settings (see #156)
- smooth filter frequency/gain/Q changes
  - quick move/automation of frequency/gain/Q will have fewer artifacts
  - filter parameter automation will take more CPU usage cause it now changes filters per sample (see the manual)

### Bug Fixes

- fix macOS standalone audio input permission request (see #146)
- fix curve db scale (see #148)
- fix multi-band selection (see #149)

### New Features

- add English 简体中文 繁體中文 Italiano 日本語 Deutsch Español tooltips
  - 日本語 Deutsch Español tooltips are translated by ChatGPT. I cannot ensure the accuracy of the translation. If you observe incorrect translations, please report them to me or submit a pull request.
- add FFT db scale choice (see #147 and the manual)
- add loudness match (see #154 and the manual)
- add solo shortcuts (by right-mouse-button double-clicking with Ctrl/Command on the band button)
- add side-chain swap (see the manual)

### Improvements

- improve GUI performance
- improve DSP performance (especially for high-order filters and dynamic filters)
- improve stability

### Others

- change the external side-chain button position to the top-right corner
  - since it is not a per-band parameter, top-right corner seems to be a better place
- change several button icons (see the manual)
  - the old ones are not intuitive enough

## 0.5.0

### BREAKING CHANGES

- change dynamic link to UI setting (the parameter is now shared across all instances)

### Bug Fixes

- fix incorrect channel layout (See #138)
- fix incorrect solo display (See #138)
- fix double-click behaviour (See #141)

### New Features

- add Equalization Match (See the manual for details)
- add UI setting import/export

### Improvements

- improve solo display
- improve GUI performance (especially when you open the UI setting panel)

## 0.4.5

### Bug Fixes

- fix nlopt library linking issue in 0.4.4 (See #132) which breaks Linux and macOS binaries

### Improvements

- improve DSP stability

## 0.4.4

### Bug Fixes

- fix uninitialized static gain compensation in some edge cases
- fix data race in some edge cases

## 0.4.3

### Bug Fixes

- fix incorrect latency when the samplerate changes after loading the plugin
- fix combobox displays in `Standalone`

### New Features

- add the resizing to default size function to UI button
- add default pass filter order & slider double-clicking to the UI setting panel
- add colour maps to the UI setting panel
- add fft resolution to the UI setting panel

### Improvements

- improve `matched phase` `mixed phase` under high samplerates
- improve spectrum display accuracy in the high-end

### Others

- change the top panel layout (move global bypass and sgc buttons outside)
- change the UI setting panel layout

## 0.4.2

### Bug Fixes

- fix incorrect curve display when adjusting Scale
- fix macOS compatibility issue (now it should support macOS 10.13 and above)

### New Features

- add & change slider value editor shortcuts
- open value editor with Ctrl/Command + mouse double-clicking for ALL sliders

### Improvements

- improve `mixed phase` phase shift continuity

## 0.4.1

### Bug Fixes

- fix some debug code

## 0.4.0

### New Features

- add parallel filter structure
- add match-phase filter structure
- add mixed-phase filter structure
- add linear-phase filter structure
- add & change shortcuts
  - fine-adjust dragger with Shift
  - find-adjust slider with Shift (changed from Ctrl/Command)
  - add a dynamic filter with Ctrl/Command + mouse double-clicking
  - turn on/off dynamic with Ctrl/Command + mouse double-clicking on the dragger
- add phase-flip button and change the `Output` panel layout

### Improvements

- add more freedom to the plugin window size
- improve DSP & GUI stability
- improve DSP & GUI performance

### Others

- change real curves to ideal curves
- change default FFT order to 12 to increase low-frequency details

## 0.3.5

### BREAKING CHANGES

- add auto dynamic threshold. When you press the dynamic threshold learning button, it will not only start the threshold learning but also automatically adjust the threshold. See the manual for more information.
- fix the reset button in the UI setting panel. When you press the reset button, it will reset colours to defaults.

### New Features

- add standalone to releases

### Others

- change the plugin logo

## 0.3.4

### BREAKING CHANGES

- remove light/dark colour modes

### New Features

- add text/background/shadow/glow colours to UI setting panel
- add multiband bypass/off
- add gain tag

### Improvements

- improve performance slightly

### Others

- change bypass buttons LAF (now the light is off when the filter is bypassed)

## 0.3.3

### New Features

- add more colours to UI setting panel
- add AAX to macOS & Windows release

## 0.3.2

### Improvements

- improve multi-band selection
- improve GUI performance

### Others

- bump to JUCE 8 (except for Linux)

## 0.3.1

### Bug Fixes

- fix mouse-wheel issues #63
- fix incorrect FFT curve at start-up

### New Features

- add filter parameter tags

### Improvements

- improve stability

## 0.3.0

### Bug Fixes

- fix collision detection

### New Features

- add state-variable filter structure
- add dynamic link
- add dynamic high-quality

### Improvements

- improve IIR filter performance
- improve spectrum display

## 0.2.0

### Bug Fixes

- fix incorrect 6dB/oct high-pass filter & high-order peak filter
- fix incorrect RMS and lookahead behavior (when the sample rate changes)
- fix resizing problems on some hosts

### New Features

- add UI setting panel
- add static gain compensation
- add mono support
- add LV2 to Windows Release

### Improvements

- improve macOS and Windows installation
- improve GUI performance
- improve stability

## 0.1.16

### Bug Fixes

- fix incorrect dynamic relative behaviour (endless loop, introduced in 0.1.14)
- fix incorrect RMS behaviour (compressor not working, introduced in 0.1.14)

## 0.1.15

### Bug Fixes

- fix incorrect notch filter (introduced in 0.1.14)

### New Features

- add slider mousewheel fine adjustment (with Ctrl/Command)

### Others

- change mousewheel behaviour when dynamic is on

## 0.1.14

### New Features

- support fixed gain/freq dragging
- add double-precision input support
- add the LV2 format to the Linux release

### Improvements

- improve stability
- improve GUI performance when the dynamic is off

## 0.1.13

### Bug Fixes

- hard-clip auto-gain to prevent audio pops

### Improvements

- makes plugin compatible with older libstdc++ (Linux)
- improve stability

## 0.1.12

### Improvements

- improve collision detection GUI
- improve coeff updating

## 0.1.11

### Bug Fixes

- fix bugs of collision detection display

## 0.1.10

### Improvements

- improve collision detection GUI

## 0.1.9

### New Features

- add multiple-filter simultaneous adjustment
- add auto gain compensation

## 0.1.8

### Improvements

- improve performance

## 0.1.7

### Bug Fixes

- fix minor bugs

### Improvements

- improve collision detecting

## 0.1.6

### New Features

- add collision detecting

## 0.1.5

### BREAKING CHANGES

- change the method of calculating high order cascading Q values

### Bug Fixes

- fix minor bugs

## 0.1.4

### Bug Fixes

- fix initial target filter gain

### New Features

- add overall bypass

## 0.1.3

### Improvements

- improve GUI performance

### Others

- adjust RMS range and initial target filter gain

## 0.1.2

### New Features

- support Direct2D rendering

### Improvements

- improve GUI performance

## 0.1.1

### Improvements

- improve GUI appearance

## 0.1.0

### New Features

- add scale and output gain adjustment
- add pitch label and reset button to filter button popup window
- add target filter knob and side filter knob

### Improvements

- improve GUI performance

## 0.0.10

### Bug Fixes

- fix text colour of text editors

### Others

- adjust padding of state panels

## 0.0.9

### Bug Fixes

- fix filter gain when added by double-clicking

### New Features

- seperate pre/post/side FFT freezing
- add more dynamic settings

### Improvements

- improve GUI performance

## 0.0.8

### Bug Fixes

- fix callbox display on Windows

### Others

- replace FFT analyzer icon with text

## 0.0.7

### Improvements

- improve GUI performance significantly on macOS

## 0.0.6

### Improvements

- improve GUI performance slightly

## 0.0.5

### New Features

- add turning on/off pre/post/side FFT seperately

### Improvements

- improve FFT GUI performance

## 0.0.4

### New Features

- add FFT style, speed and tilt adjustment

## 0.0.3

### New Features

- add rotary slider value editing

### Others

- adjust FFT speed and resolution

## 0.0.2

### Improvements

- improve FFT analyzer performance

### Others

- remove LV2 target from CMake to speed up the CI
