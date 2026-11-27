#!/bin/bash
# PortMaster launcher for the Galaxy on Fire port (fishlabs-recomp).

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/gof1"
cd "$GAMEDIR"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

export XDG_DATA_HOME="$GAMEDIR/conf"
mkdir -p "$XDG_DATA_HOME"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export LD_LIBRARY_PATH="$GAMEDIR/libs.${DEVICE_ARCH}:$LD_LIBRARY_PATH"

if [ ! -f "$GAMEDIR/galaxy_on_fire_3d.jar" ]; then
  echo "Galaxy on Fire: copy your own English .jar of the game (J2ME, Mascot Capsule build) into ports/gof1 as galaxy_on_fire_3d.jar and start again."
  echo "Galaxy on Fire: положите свой английский .jar игры (J2ME, версия на Mascot Capsule) в ports/gof1 под именем galaxy_on_fire_3d.jar и запустите снова."
  sleep 5
  pm_finish
  exit 1
fi

# gptokeyb only provides the exit hotkey: the game reads the pad itself.
$GPTOKEYB "gof1.${DEVICE_ARCH}" &
pm_platform_helper "$GAMEDIR/gof1.${DEVICE_ARCH}"
./gof1.${DEVICE_ARCH} "$GAMEDIR/"

pm_finish
