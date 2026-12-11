# Building ChaosSynth on Windows (from zero)

You said you have neither Visual Studio nor CMake installed. This is the full,
nothing-assumed path from a bare Windows PC to a working `ChaosSynth.vst3` in
FL Studio. Budget ~30–60 min, most of it waiting on downloads.

You do **not** need to download JUCE yourself — the build fetches it
automatically the first time.

---

## Step 1 — Install Visual Studio 2022 Community (free)

1. Download from <https://visualstudio.microsoft.com/vs/community/>.
2. Run the installer. On the **Workloads** screen, tick
   **"Desktop development with C++"**. That single workload includes the C++
   compiler (MSVC) **and** a bundled CMake, so you don't install CMake
   separately.
3. Install. This is the big download (several GB). Reboot if it asks.

> If you'd rather keep it lean: you only truly need the "MSVC v143" compiler,
> the "Windows 11 SDK", and "C++ CMake tools for Windows" components. The full
> workload just ticks all of them for you.

## Step 2 — Get the code

If you use Git:
```bat
git clone https://github.com/TromboneStevens/synthgen.git
cd synthgen\chaossynth
```
No Git? Download the repo ZIP from GitHub (green **Code → Download ZIP**),
unzip it, and open a terminal in the `synthgen\chaossynth` folder.

## Step 3 — Build (one command)

Open **"x64 Native Tools Command Prompt for VS 2022"** from the Start menu
(this is a normal command prompt with the compiler already on PATH), `cd` into
`synthgen\chaossynth`, then run:

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target ChaosSynth_VST3
```

- The **first** `cmake -B build` downloads JUCE (a few minutes — normal).
- The build produces the plugin. When it finishes you'll find:
  ```
  build\ChaosSynth_artefacts\Release\VST3\ChaosSynth.vst3
  ```

## Step 4 — Install the plugin for FL Studio

Copy the whole `ChaosSynth.vst3` folder to the standard VST3 location:

```
C:\Program Files\Common Files\VST3\
```

(Copy the `.vst3` item as-is — on Windows a VST3 is actually a folder bundle.)

## Step 5 — Scan it in FL Studio

1. FL Studio → **Options → Manage plugins**.
2. Make sure `C:\Program Files\Common Files\VST3` is in the search paths.
3. Click **Find plugins** (a full/verified rescan).
4. ChaosSynth appears in the plugin list. Add it to a channel, play some notes,
   and smash the **RANDOMIZE** button. Drag the **CHAOS** slider up for wilder
   results.

---

## Rebuilding after a code change

Just rerun the build command and re-copy the `.vst3`:
```bat
cmake --build build --config Release --target ChaosSynth_VST3
```
(The JUCE download is cached; rebuilds are fast.)

### Optional: auto-install on every build

Open `CMakeLists.txt` and set `COPY_PLUGIN_AFTER_BUILD TRUE`. JUCE will then
copy the built `.vst3` straight into your user VST3 folder each build, so you
only need to rescan in FL (or just reload the plugin).

---

## Troubleshooting

- **"cmake is not recognized"** — you opened a plain Command Prompt. Use the
  **x64 Native Tools Command Prompt for VS 2022** instead (it adds CMake and the
  compiler to PATH). Alternatively, open the `chaossynth` folder directly in
  Visual Studio 2022 (**File → Open → Folder**); VS detects the `CMakeLists.txt`
  and offers a Build menu.
- **FL doesn't see the plugin** — confirm you copied to
  `C:\Program Files\Common Files\VST3\`, then do a full rescan (**Find
  plugins**, not just a quick refresh). Make sure FL is running as 64-bit
  (it is by default on modern installs).
- **Build errors about JUCE download** — check your internet connection; the
  first configure needs to reach github.com.
