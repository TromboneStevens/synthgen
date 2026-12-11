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

**The build installs it for you automatically.** `CMakeLists.txt` is set to copy
the built `ChaosSynth.vst3` into a per-user VST3 folder after every build:

```
C:\Users\<you>\AppData\Local\Programs\Common\VST3\
```

This folder needs no Administrator rights, so the build never hits a
"Permission denied" error (unlike `C:\Program Files\Common Files\VST3`). The
configure step prints the exact path it will use
(`ChaosSynth: VST3 will auto-install to ...`).

You only have to tell FL about this folder **once** (next step). After that,
every rebuild drops the new plugin straight in.

> Prefer the system folder instead? You can still copy
> `build\ChaosSynth_artefacts\Release\VST3\ChaosSynth.vst3` into
> `C:\Program Files\Common Files\VST3\` manually (Explorer will ask for admin
> and you click Continue). But the per-user folder above is simpler.

## Step 5 — Scan it in FL Studio

1. FL Studio → **Options → Manage plugins**.
2. Under **Plugin search paths**, add the per-user folder (click the folder
   icon and browse to it, or paste it):
   ```
   C:\Users\<you>\AppData\Local\Programs\Common\VST3
   ```
   (Replace `<you>` with your Windows username, e.g. `dunde`. You only do this
   once. `AppData` is a hidden folder — paste the path directly if you don't
   see it.)
3. Click **Find plugins** (a full/verified rescan).
4. ChaosSynth appears in the plugin list. Add it to a channel, play some notes,
   and smash the **RANDOMIZE** button. Drag the **CHAOS** slider up for wilder
   results, and use the **FX** toggles to hear each effect in/out.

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
