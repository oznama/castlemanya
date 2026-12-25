# PSn00bSDK example CMake script
# (C) 2021 spicyjpeg - MPL licensed

cmake_minimum_required(VERSION 3.21)

project(
	castlemanya
	LANGUAGES    C CXX ASM
	VERSION      1.0.0
	DESCRIPTION  "CastleManyA my custom Castlevania game"
	HOMEPAGE_URL "http://lameguy64.net/?page=psn00bsdk"
)

psn00bsdk_add_executable(
	castlemanya GPREL
	main.c
	engine/game_settings.c
	engine/input.c
	engine/audio.c
	engine/cd_loader.c
	engine/loader.c
	gameplay/many.c
	gameplay/misc.c
	gameplay/enemy.c
	gameplay/enemy_spawn.c
	gameplay/ground_enemy.c
	gameplay/bat.c
	gameplay/zombie.c
	gameplay/merman.c
	gameplay/flying_demon.c
	gameplay/iori.c
	gameplay/oziel.c
	gameplay/npc.c
	gameplay/event_system.c
	graphics/animation.c
	graphics/door.c
	graphics/graphic.c
	helpers/collisions.c
	helpers/level/level_generator.c
	helpers/level/level_manager.c
	helpers/utils.c
	ui/frame.c
	ui/game_over.c
	ui/menu.c
	ui/splash_screen.c
	ui/pause_menu.c
	ui/event_banner.c
	ui/gameplay.c
	world/level_config.c
	world/level01_data.c
	world/level02_data.c
	world/level03_data.c
	world/level04_data.c
	world/level05_data.c
	world/level06_data.c
	world/level07_data.c
	world/level08_data.c
	world/level01.c
	world/level02.c
	world/level03.c
	world/level04.c
	world/level07.c
)

psn00bsdk_add_cd_image(
	castlemanya_iso      # Target name
	castlemanya # Output file name (= castlemanya.bin + castlemanya.cue)
	iso.xml  # Path to config file
	DEPENDS castlemanya system.cnf
)

psn00bsdk_target_incbin(castlemanya PRIVATE loader_tim assets/images/Many-loading.tim)
psn00bsdk_target_incbin(castlemanya PRIVATE many_tim assets/images/Many-face.tim)