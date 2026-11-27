# Third-party notices

## J2ME-Loader micro3D loader (Apache-2.0)
`cpp/engine/micro3d/model.cpp` ports the MBAC/MTRA decoding and bone-action evaluation from J2ME-Loader (Copyright 2020 Yury Kharchenko, https://github.com/nikita36078/J2ME-Loader, Apache License 2.0). The port follows the copy adapted in Abyssal (Apache-2.0, `runtime/java/com/mascotcapsule/micro3d/v3`). It is rewritten in C++, adds stricter size checks, and changes no behaviour.

## zlib
Used to inflate JAR entries. zlib license.

## opencore-amr 0.1.6, AMR-NB decoder (Apache-2.0)
`cpp/third_party/opencore-amrnb` holds the decoder part of opencore-amr (https://sourceforge.net/projects/opencore-amr/, from the Android Open Source Project's PacketVideo OpenCORE; Copyright (C) 1998-2009 PacketVideo, 2009 Martin Storsjo). Files are copied unchanged; the encoder is left out. License text: `cpp/third_party/opencore-amrnb/LICENSE`.

## TinySoundFont (MIT)
`cpp/third_party/tsf.h`, Copyright (C) 2017-2025 Bernhard Schelling, based on SFZero, Copyright (C) 2012 Steve Folta (https://github.com/schellingb/TinySoundFont). The MIT license text is at the top of the file.

## GeneralUser GS 2.0.3 SoundFont
By S. Christian Collins (https://schristiancollins.com/generaluser.php). The games embed a subset generated locally by `tools/build_soundfont.py` (only the presets and notes the games' MIDI files use, resampled to 22 kHz); the generated file is not in the repository. Its license (free use in software projects, modification allowed) is in `cpp/dist/SOUNDFONT-LICENSE.txt`.

## Heroes Lore port
The MIDI reader, the compressed SoundFont loader and `tools/build_soundfont.py` come from the author's own Heroes Lore: Wind of Soltia port.
