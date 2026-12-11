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

## Step 3 — Build (as Administrator, one command)

Because the build auto-installs into `C:\Program Files\Common Files\VST3`
(write-protected), run it from an **Administrator** terminal so the copy step
doesn't hit "Permission denied".

1. Start menu → find **"x64 Native Tools Command Prompt for VS 2022"** (or for
   your VS version) → **right-click → Run as administrator**.
2. `cd` into your project folder, e.g.:
   ```bat
   cd "C:\Users\dunde\Desktop\New folder (2)\synthgen\chaossynth"
   ```
3. Build:
   ```bat
   cmake -B build -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Release --target ChaosSynth_VST3
   ```

> On VS 18 use `-G "Visual Studio 18"` instead of `"Visual Studio 17 2022"`.
>
> Want to install somewhere that needs no admin? Pass a destination you own:
> ```bat
> cmake -B build -G "Visual Studio 18" -A x64 -DCHAOS_VST3_DEST="C:/MyPlugins/VST3"
> ```
> Then add that folder to FL's plugin search paths and build from a normal
> terminal.

- The **first** `cmake -B build` downloads JUCE (a few minutes — normal).
- The build produces the plugin. When it finishes you'll find:
  ```
  build\ChaosSynth_artefacts\Release\VST3\ChaosSynth.vst3
  ```

## Step 4 — Install the plugin for FL Studio

**The build installs it for you automatically** into the standard VST3 folder
that FL Studio already scans by default:

```
C:\Program Files\Common Files\VST3\
```

That folder is write-protected, so you must run the build from an
**Administrator terminal** (see Step 3b) for the auto-copy to succeed. Because
FL scans this folder out of the box, you do **not** need to add any custom
plugin search path.

> **Why not AppData?** An earlier setup copied to a per-user AppData folder to
> avoid the admin prompt, but FL Studio would not reliably scan it. The system
> folder above is the one FL finds every time, so that is what we target.

> If you ever can't use an admin terminal: a normal build still produces the
> plugin at `build\ChaosSynth_artefacts\Release\VST3\ChaosSynth.vst3` (only the
> final copy fails). Copy that folder into `C:\Program Files\Common Files\VST3\`
> in Explorer — Windows prompts for admin, click **Continue**.

## Step 5 — Scan it in FL Studio

1. FL Studio → **Options → Manage plugins**.
2. Make sure `C:\Program Files\Common Files\VST3` is in the search paths (FL
   includes it by default — no need to add a custom path).
3. Toggle **Verify plugins** ON, then click **Find plugins** (full rescan).
4. ChaosSynth appears as a **VST3 instrument/generator**. Search "chaos" in the
   plugin picker, add it to a channel, play some notes, and smash the
   **RANDOMIZE** button. Drag the **CHAOS** slider up for wilder results, and
   use the **FX** toggles to hear each effect in/out.

---

## Rebuilding after a code change

Just rerun the build command:
```bat
cmake --build build --config Release --target ChaosSynth_VST3
```
The new plugin is auto-copied into your per-user VST3 folder. In FL, reload the
plugin (remove and re-add it, or reopen the project) to pick up the new build.
The JUCE download is cached, so rebuilds are fast.

> After a `git pull` that changes `CMakeLists.txt`, reconfigure once before
> building:
> ```bat
> cmake -B build -G "Visual Studio 18" -A x64
> ```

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
