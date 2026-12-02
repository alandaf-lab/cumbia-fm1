# CUMBIA

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

**A pocket sonidero for the M-VAVE FM-1, by Alan Daf.** CUMBIA generates Colombian cumbia the way it is played in Monterrey: you don't program it, you direct it. Roll a new song, slow it down into a *rebajada*, switch the bass, add boom bap, fire the shouts on the black keys and play your own accordion on the white keys.

**Un sonidero de bolsillo para el M-VAVE FM-1, por Alan Daf.** CUMBIA genera cumbia colombiana como se toca en Monterrey: no la programas, la diriges.

## Install / Instalar

Connect your FM-1 by USB and use the installer at **[pocketcumbia.com](https://pocketcumbia.com/)** in Chrome or Edge on a computer. It installs the firmware, the device restarts, and then it loads the sounds. The installer also offers the way back to the official M-VAVE firmware (V15 or V16).

- [Web page, manual and history](https://pocketcumbia.com/) (Spanish / English)
- [Play it in the browser](https://pocketcumbia.com/play/)
- [El puente del papa](https://pocketcumbia.com/puente/): cumbias made with CUMBIA by the community; record and share yours
- [Releases](https://github.com/alandaf-lab/cumbia-fm1/releases)
- [Building from source](BUILDING.md)

## Sounds

Percussion and accordion come from free, royalty-free sample banks; the shouts are the author's own recordings. Piano, flute and sax are CC0 (VSCO-2-CE, VCSL), inherited from Felucca. See [LICENSING.md](LICENSING.md) and [CREDITS.md](CREDITS.md).

## Based on Felucca

CUMBIA is a fork of **[Felucca](https://github.com/hugelton/Felucca)** by Leo Kuroshita (@kurogedelic) / Hügelton Instruments, the open-source firmware for the FM-1. It keeps Felucca's engine, hardware layer and update loader, and adds its own cumbia generator, interface, graphics and sounds, with its own device identity (FM-1_925). Thanks to Felucca for making this possible. CUMBIA is an independent project: please don't ask the Felucca maintainers for support with it.

## Credits and licence

CUMBIA: Alan Daf. Free software under [GPL-3.0-only](LICENSE), like Felucca. The engines ([Felucca-Engines](https://github.com/hugelton/Felucca-Engines), MIT) and the hardware layer ([felucca-bsp](https://github.com/hugelton/felucca-bsp), MPL-2.0) keep their own licences.

Homage to Celso Piña, Sonido Dueñez, the cholombianos of Monterrey and everyone who has built this movement.

M-VAVE and FM-1 are trademarks of their respective owners. CUMBIA is not affiliated with, endorsed by or supported by M-VAVE.

Felucca: Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments.
CUMBIA changes: Copyright (C) 2026 Alan Daf.
