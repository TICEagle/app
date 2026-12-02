# CEagle

CEagle installs programs on your TI-84 Plus CE straight from [ceagle.cc](https://ceagle.cc). Browse and search projects, install them with everything they need, keep them up to date and remove them again, all on the calculator.

## What you need

| What | Why |
| --- | --- |
| A TI-84 Plus CE | |
| [arTIfiCE](https://yvantt.github.io/arTIfiCE/) on OS 5.5.1 and newer | The CEagle installer is an assembly program, and OS 5.5.1 and newer only run assembly programs through the arTIfiCE jailbreak |
| A USB Ethernet adapter on an OTG cable, or the lwIP-CE Wi-Fi bridge | The network |
| [lwIP-CE](https://github.com/cagscalclabs/lwip-ce) 3.2.3 or newer | The network stack. Follow its [getting started guide](https://cagscalclabs.github.io/lwip-ce/getting-started.html) and run its installer, `prgmINSTALL`, once |
| The [CE C libraries](https://tiny.cc/clibs) (`clibs.8xg`) | CEagle and lwIP-CE both need them |

## Install

Send `CEAGLE.8xp` to your calculator and run `prgmCEAGLE` from the home screen once. It installs the CEagle app, and you can delete `CEAGLE` afterwards. Plug in the network adapter and open CEagle with the apps key. CEagle gets a network address on its own; the first start can take a few seconds. CEagle updates itself and quits when it did; open it again with the apps key.

On OS 5.5.1 and newer the calculator refuses to run assembly programs like the installer. Install [arTIfiCE](https://yvantt.github.io/arTIfiCE/) first and run `prgmCEAGLE` through it.

To update CEagle itself, install the project `ceagle` from inside CEagle, then quit and start it again.

## Using it

The five labels at the bottom of the screen belong to the five keys under the screen, y= to graph.

| Screen | Keys |
| --- | --- |
| Browse | up and down to choose, enter to open, y= to search, window to switch between All, BASIC, ASM/C, Libraries, AppVars and Python, graph to pick a category (Games, Math, Science, Study, Programming, Graphics, Utilities, Other or All), left and right for more pages, zoom (labelled Updates) for your installed projects, trace for settings, clear to quit |
| Project | enter to install or update, del to uninstall, zoom (labelled Notes) to read what's new in the latest version, clear to go back |
| Category | up and down to choose, enter to show that category, clear to keep the one you had. It works together with the search and the kind |
| Review | up and down to look through the projects an install needs, enter to install, clear to cancel |
| Installed | enter to update the selected project, del to uninstall it, zoom (labelled Find) to look for programs you sent yourself, clear to go back |
| Found | up and down to choose, enter to let CEagle keep track of that program, clear to go back |
| Settings | enter to turn pre-releases on and off, clear to go back |

In a text field, alpha switches between letters and digits, del erases, enter confirms and clear empties the field or cancels. Clear also stops a download at any moment.

## What CEagle does for you

- Before an install that needs other projects or can do something risky, it shows a review: every project it will install or update, how much it downloads, and what the program can do, like "Deletes variables" or "Writes to flash memory". Nothing happens until you press enter.
- It installs every library and file a project needs, and checks that there is enough free RAM and archive before it writes anything.
- Every file is checked against its size and SHA-256 while it downloads. A broken or cut off download is deleted, and nothing else changes.
- It never overwrites a variable that another installed project owns, or a program of your own with the same name as the project you install. When a library or another file a project needs is already on your calculator with different contents, it asks first, because replacing it deletes your copy and anything saved in it.
- Find, on the Installed screen, checks the programs and appvars you sent to the calculator yourself, for example with TI Connect CE. Those that are exactly a release on CEagle are listed, and enter lets CEagle keep track of one, so it can update it later. Files it is missing are downloaded like in a normal install.
- It keeps a library as long as an installed program still needs it.
- If a project you installed is taken down from CEagle, it tells you and offers to delete it.

Programs, appvars, strings and matrices go to the archive when the author asks for it. Lists, pictures and images always stay in RAM.

CEagle keeps its list of installed projects in the appvar `CEAGLEDB` and its settings in `CEAGLECF`, both archived, so a RAM reset keeps them.

## Building

You need the [CE C toolchain](https://github.com/CE-Programming/toolchain) with lwIP-CE 3.2.3 installed into it, so that `lwip.h` and its library are found, and [CE_app_tools](https://github.com/alessiodam/CE_app_tools) next to this repository's parent folder (or `make APP_TOOLS=path`).

```sh
make
```

This builds the app `bin/CEagle.8ek` and the installer `bin/CEAGLE.8xp`. The host unit tests need `clang` and OpenSSL's `libcrypto`:

```sh
make -C tests/host
```

## License

CEagle is free software under the GNU General Public License, version 3. See `LICENSE`.
