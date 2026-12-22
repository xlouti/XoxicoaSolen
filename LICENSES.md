# Third-Party Libraries & Licenses

## Xoxicoa Solen Source Code
- **License:** GNU Affero General Public License v3.0 or later (**AGPL-3.0-or-later**).
- **Why:** Xoxicoa Solen is published as a public open-source repository linked against JUCE 8.0.4 under JUCE's open-source AGPLv3 option. If Xoxicoa Solen is later distributed as a closed-source commercial product, a commercial JUCE 8/9 license (Starter is free up to $20,000 annual revenue; Indie is $40/mo or $800 perpetual up to $300,000; Pro is $175/mo unlimited) must be held instead of AGPLv3.

## Third-Party Dependencies
1. **JUCE 8.0.4** (`https://github.com/juce-framework/JUCE`, tag `8.0.4`)
   - **License:** Dual-licensed under **AGPLv3** or the commercial **JUCE 8 End User Licence Agreement** (`https://juce.com/legal/juce-8-licence/`).
   - **Usage:** Plugin framework (VST3/AU/Standalone wrappers, audio/MIDI plumbing, vector GUI).

2. **Steinberg VST 3 SDK** (bundled inside JUCE 8.0.4's `juce_audio_processors`)
   - **License:** Dual-licensed under **GPLv3** / Steinberg Proprietary VST 3 License as bundled in JUCE 8.0.4 (note: Steinberg moved VST 3 SDK 3.8+ to the **MIT License** in October 2025).
   - **Usage:** VST3 plugin interface headers.

3. **Tracktion pluginval v1.0.4** (`https://github.com/Tracktion/pluginval`, tag `v1.0.4`)
   - **License:** **GPL-3.0**.
   - **Usage:** Automated CI validation tool only (run on the compiled VST3 at strictness level 10 on GitHub Actions). Not linked into or distributed with Xoxicoa Solen.
