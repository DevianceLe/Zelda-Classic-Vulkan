cmake_minimum_required(VERSION 3.5)
set(CMAKE_CONFIGURATION_TYPES Debug Release CACHE TYPE INTERNAL FORCE)
project (ZeldaClassic)

# Linux's C++ library refuses <atomic> and friends in C++98 mode (Android's doesn't mind).
# devkitA64 (Nintendo Switch) uses the same libstdc++.
if((UNIX AND NOT APPLE AND NOT ANDROID) OR NINTENDO_SWITCH)
	set(CMAKE_CXX_STANDARD 11)
else()
	set(CMAKE_CXX_STANDARD 98)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(WANT_ZSCRIPT "Enable ZScript Compiler" on)

if(UNIX AND NOT APPLE AND NOT NINTENDO_SWITCH)
	set(LINUX TRUE)
endif()

#############################################################
# Source file lists
#############################################################

# The game's sources (modules/zelda) and ZQuest's (modules/zquest); src/port/CMakeLists.txt and
# src/port/zqeditor.cmake add the port's own and build zplayer and zqeditor from them.
set(ZCSOUNDSOURCES
	src/zcmusicd.cpp
	src/alleg_compat.cpp
)

set(ZELDA_MODULES
	${CMAKE_SOURCE_DIR}/modules/zelda/ZeldaCore.txt
	${CMAKE_SOURCE_DIR}/modules/zelda/ZeldaGUI.txt
	${CMAKE_SOURCE_DIR}/modules/zelda/ZeldaSprite.txt
	${CMAKE_SOURCE_DIR}/modules/zelda/ZeldaSubscreen.txt
)

set(ZQUEST_MODULES
	${CMAKE_SOURCE_DIR}/modules/zquest/ZQuestCore.txt
	${CMAKE_SOURCE_DIR}/modules/zquest/ZQuestGUI.txt
	${CMAKE_SOURCE_DIR}/modules/zquest/ZQuestMisc.txt
	${CMAKE_SOURCE_DIR}/modules/zquest/ZQuestZScript.txt
	${CMAKE_SOURCE_DIR}/modules/zquest/ZQuestZScriptNP.txt
)

foreach(module ${ZELDA_MODULES} ${ZQUEST_MODULES})
	include(${module})
endforeach()

#############################################################
# Global settings for the different platforms
#############################################################

# (The ALLEGRO_ names are what the game's sources ask for the platform by; src/port/include
# has the headers that answer to them. No Allegro is used.)
if(MSVC)
	add_definitions(-DALLEGRO_MSVC)

	if(MSVC_VERSION GREATER 1500)
		add_definitions(-DALLEGRO_HAVE_STDINT_H)
	endif()

	add_compile_options("$<$<CONFIG:DEBUG>:/MTd>")
	add_compile_options("$<$<CONFIG:RELEASE>:/MT>")

	# REQUIRED or else MSVC throws internal compiler error(!)
	add_compile_options("$<$<CONFIG:RELEASE>:/fp:fast>")
	add_definitions(-D_CRT_SECURE_NO_WARNINGS)
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} /NODEFAULTLIB:LIBCD /DEBUG")
elseif(LINUX)
	add_definitions(-DALLEGRO_UNIX)
	add_definitions(-DALLEGRO_LINUX) # Mistakenly used in the source.
endif()

#############################################################
# zplayer and zqeditor (SDL3 + Vulkan)
#############################################################

option(ZC_BUILD_ZPLAYER "Build the player and ZQuest (src/port)" ON)
if(ZC_BUILD_ZPLAYER)
	add_subdirectory(src/port)
endif()
