# BeatVernier

[한국어](README.md) · **English** · **1.1** · [Use and redistribution](#license)

BeatVernier shows how early or late each bass note lands in milliseconds. Use **free practice** to check the notes you play, or **build your own rhythm** to track missed and extra notes as well.

[Install](#install) · [First session](#your-first-practice-session) · [Build your own rhythm](#build-your-own-rhythm) · [DAW setup](#use-it-in-your-daw) · [Save sessions](#save-your-sessions)

![Four beats split into eight steps with notes on 1, 4, 5 and 8. One missed note, one extra note and a final note 4 ms late.](docs/practice-en.png)

*Example using test signals. The bottom row is the latest note.*

- The **center line** is the target. Left means early (RUSH) and right means late (DRAG). **+4.0 MS** means the last note landed four milliseconds late.
- **POCKET 10/11** means ten of the eleven scored notes fell inside the green band. **MISS 1** and **EXTRA 1** are counted separately.
- **AVG POS** shows whether you tend to play early or late. **STEADY** measures how much your timing varies. Lower means more consistent.

## Install

Windows and macOS builds include a standalone app and a VST3 effect. Linux builds are also available. Download a published build from [GitHub Releases](https://github.com/DeanBSKim/BeatVernier/releases). Pattern practice requires **1.1 or later**. GitHub’s **Code → Download ZIP** contains [source code](docs/build.md).

| System | How |
|---|---|
| Windows 10 or 11, x64 | Close your DAW, run `BeatVernier-Setup.exe` and select **English**. The standalone app and VST3 are checked by default. Clear **Create a desktop shortcut** if you don’t want an icon on your desktop. Launch BeatVernier from Start. |
| macOS 12 or later (Intel · Apple Silicon) | Open `BeatVernier.dmg`. Drag `BeatVernier.app` to Applications. In Finder, press Shift-Command-G and copy `BeatVernier.vst3` to `~/Library/Audio/Plug-Ins/VST3` (create the folder if missing). [Installation guide](macos/Install.txt) |
| Linux, x86-64 | Download the Linux archive from Releases or build the [standalone app, CLAP or VST3](docs/build.md). The standalone app has a visual beat and an audible pattern guide. |

If you downloaded the portable Windows ZIP, extract all of it and run `BeatVernier.exe`.

Windows code signing and Apple notarization are pending, so your OS may block the app. Testing across audio interfaces, DAWs and real Macs is still in progress. If something breaks, please [open an issue](https://github.com/DeanBSKim/BeatVernier/issues/new).

## Your first practice session

These steps are for the Windows standalone app. No bass at hand? Choose **OPT → DEMO** for a [sample session](docs/demo-en.png). Choose **OPT → LIVE** to edit a pattern.

1. **Connect your bass.** In the menu at the top of the window, choose your audio interface under **Input** and the device your headphones are plugged into under **Output**. Then open **SETUP → AUDIO** and choose **DI**. If you are using a laptop microphone, choose **MIC**.
2. **Turn on the click.** Use wired headphones and turn the volume down, then press **CLK OFF** once so it reads **CLK LOW**. Around 80 BPM is a good start.
3. **Press START and play.** After the four-beat count-in, play one note per beat on a single pitch. Each note appears on screen as you play it.

Adjust the green band under **SETUP → VIEW**. Choose Easy (±20 ms), Normal (±15 ms, default) or Tight (±10 ms).

To practice eighth notes, press **GRID 1/4** so it reads **1/8**. Each press moves through 1/4, 1/8, 1/16, 1/8T (triplets) and SWING.

<details>
<summary>Can't hear your bass, or hearing it twice?</summary>

If your interface has Direct Monitor, turn it on and leave **MONITOR** off in the app. To hear your bass through the app instead, turn Direct Monitor off and pick your bass input under **MONITOR**. With both on, you may hear every note twice.

</details>

## Build your own rhythm

Stop practice and press **PATTERN** at the bottom. Divide **1–4 beats** into **1–32 equal steps** and choose where to play and where to rest. You can change the beat and step counts directly, or pick one of the starter examples below.

![The pattern editor with four beats, eight steps and notes on steps 1, 4, 5 and 8](docs/pattern-en.png)

Try mixing notes on and between beats. Count evenly and play only the **bold** words.

> **One** and　 two **and**　 **three** and　 four **and**

1. Set **4 BEATS** and **8 STEPS**, then press **ALL**. Each beat now has two steps.
2. Click steps **2, 3, 6 and 7** to turn them into rests (−). Play the green steps **1, 4, 5 and 8**.
3. Press **▶ PREVIEW** to hear one cycle. Turn **GUIDE** on and press **APPLY → START** to hear a cue for each note. Once you know the rhythm, switch off the guide and keep the reference click.
4. **Make it your own.** Try turning step 4 off and step 3 on. Press **▶ PREVIEW** again to hear the second note land half a beat earlier.

| Goal | How |
|---|---|
| Follow the pattern | Numbers 1–4 at the top show the beat. The boxes underneath show the pattern. |
| Read the results | **MISS** counts skipped notes. **EXTRA** counts notes on rests or additional notes within a step. Both are excluded from AVG POS and STEADY. |
| Practice it again | Choose **SLOT 1–4 → SAVE** in the editor to overwrite that slot. **LOAD → APPLY** recalls the pattern at your current tempo. |
| Start from a preset | Select **1 BEAT / 3**, **2 BEATS / 3**, **1 BEAT / 5** or **3 + 3 + 2**, then toggle any steps you like. |
| Return to free practice | **GRID 1/4** at the bottom or **FREE** in the editor returns to the 1/4 grid and scores only the timing of the notes you play. |

Applying a different pattern resets your results. [Export your session](#save-your-sessions) first if you want to keep it.

## More exercises

Use the numbers at the top to choose which beats you hear. The steps you selected in your pattern stay the same.

| Exercise | Setting |
|---|---|
| Hear only beats 2 and 4 | Click **2**, then **4** at the top |
| Hold a bar with only the downbeat | Shift-click **1** at the top |
| Keep the tempo when the click drops out | **SETUP → RHYTHM → GAP**. The click and guide drop out every fourth bar. |
| Swing | Set **GRID** to **SWING** and adjust the split from 55% to 67% in **SETUP → RHYTHM**. Click the center to return to 2:1. |
| Play slightly behind the beat | Set **SETUP → RHYTHM → TARGET** to **+10 MS**. A note 10 ms late then reads 0. |

## Use it in your DAW

The plug-in works in Windows x64 and macOS DAWs that load **VST3 audio effects**. AU for Logic Pro and GarageBand is not included. It has not been tested in every DAW.

1. Install the VST3 with `BeatVernier-Setup.exe` or `BeatVernier.dmg` as described above, then reopen your DAW and rescan plug-ins. For the portable ZIP, close your DAW and run `Install-VST3.cmd`. If you built it yourself, follow the [build guide](docs/build.md).
2. Add **BeatVernier** as an effect on your bass track and enable input monitoring. Some DAWs also need the track armed. Keep the plug-in window open while you practice.
3. To play along with a song, choose **DAW** mode and start playback. To use only the metronome, press **+ CLICK**.

**Turn off the plug-in’s click and guide before recording or rendering in real time.** Both can end up in the output.

<details>
<summary>Plug-in missing, no click, or an older project that uses BeatVernier Click</summary>

- On Windows, add `%LOCALAPPDATA%\Programs\Common\VST3` to your DAW's VST3 search paths and rescan. In REAPER, open Preferences → Plug-ins → VST → Edit path list → Add, then select **Re-scan**.
- With playback stopped, you only hear the click if your DAW keeps processing audio on the track.
- **BeatVernier Click** has the same click feature. If a project was saved with that name, install that edition.

</details>

## Save your sessions

**OPT → SUMMARY / EXPORT** saves a CSV, Markdown or text report, or copies a coaching prompt for an AI assistant. Save before you start another session or close the plug-in window.

Once you have a few CSV files, download [trends.html](tools/trends.html) and open it in a browser to compare your timing week by week: how much it scatters, and how many notes land within your chosen pocket band (**±15 / ±20 / ±10 ms**). Its labels are in Korean, but it reads English exports too.

BeatVernier does not record your playing or upload your logs automatically.

## More

These pages are in Korean: [detailed guide](docs/guide.md) · [design and benchmark notes](docs/background.md) · [test results](docs/validation.md) · [build commands](docs/build.md) · [report an issue](https://github.com/DeanBSKim/BeatVernier/issues/new)

<details>
<summary>Implementation and credits</summary>

BeatVernier started as a way to check a note's timing without stopping to zoom in on a waveform.

The [C++20 analysis engine](Timing.h) finds where each note starts and compares it with the timing grid. The Windows standalone app is about 380 KiB and each VST3 module is about 323 KiB. The plug-in reports zero added samples of latency to the host. Your interface and driver still add their own. External code used in the build is listed in [Dependencies.cmake](cmake/Dependencies.cmake).

Thanks to Jakob Abeßer and Fraunhofer IDMT for publishing the [IDMT-SMT-Bass-Single-Track dataset](https://doi.org/10.5281/zenodo.7544099), and to Hegel Pedroza et al. for publishing [Guitar-TECHS](https://zenodo.org/records/14963133) (ICASSP 2025, `CC BY 4.0`), used to evaluate bass and electric guitar onset detection. The recordings and annotations are not redistributed.

</details>

## License

**Individuals and businesses can use BeatVernier for free.** Paid lessons, performances, commercial recordings, monetized videos and use as a plug-in in a paid DAW are allowed. You can sell your work and keep your earnings.

**Changes published under the [BeatVernier Source-Available License](LICENSE) after v1.0** may be studied, modified and shared for free. Include the license and applicable notices when redistributing, and identify your changes.

Separate permission from the rights holders is required to:

- Sell or charge for access to the covered software, including modified versions.
- Include covered code or plug-ins in a commercial software product, device or online service offered to others.

[BeatVernier 1.0](https://github.com/DeanBSKim/BeatVernier/releases/tag/v1.0) and material carried over from that release remain available under [Apache 2.0](licenses/Apache-2.0.txt). The [Korean font](docs/Hangul-OFL.txt) and third-party components retain their own licenses.
