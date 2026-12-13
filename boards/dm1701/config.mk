# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# DM-1701 feature defaults (config/features.mk lists them all). 720 KB for code and read-only data: flash sectors 3-9,
# 0x0800C000 to 0x080BFFFF; the codec runs in place in sectors 10 and 11, which the app never links into
# (boards/dm1701/memory.ld, docs/spec/codec-dm1701.md). docs/feature-matrix.md has the image's size
# 160x120 display. The fault trace, the large font and LTO follow the platform (platform/stm32f4/config.mk)
# Safe area: the lens hides about 5 px left and right (bench, 2026-10-09). Top and bottom are 0: the 5 px there were
# dead space on the radio (owner, 2026-10-11). Left and right stay 5 until checked on the radio the same way
CONFIG_DISPLAY_INSET ?= 5
CONFIG_DISPLAY_INSET_TOP ?= 0
CONFIG_DISPLAY_INSET_BOTTOM ?= 0
# APRS receive takes the HR_C6000's FM receive audio from the I2S stream (docs/spec/aprs.md 5.3). The iGate (RF to
# APRS-IS through tools/aprs_gate.py, 1.9 KB) is off by default
CONFIG_APRS_IGATE ?= n
# M17 voice runs the CPU at 144 MHz: the codec's decode doesn't keep up at 72 (docs/spec/hardware-dm1701.md 1.2.1).
# Recursive, so it reads CONFIG_M17_VOICE after config/features.mk sets its default; STM32_SYSCLK_MHZ=72 on the
# command line still wins
STM32_SYSCLK_MHZ ?= $(if $(filter y,$(CONFIG_M17_VOICE)),144,72)
# ...but only while the codec runs: 72 MHz the rest of the time (platform/stm32f4/cpu_speed.c). 0 keeps 144 always
STM32_CPU_DYNAMIC ?= $(if $(filter 144,$(STM32_SYSCLK_MHZ)),1,0)
# Stored uncompressed, web control's page and drawing take about 15 KB more flash, and this image has no room
# for them (4.3 KB over): CONFIG_NET_HTTP_GZIP=n builds the plain status page instead
CONFIG_NET_WEBCTL ?= $(CONFIG_NET_HTTP_GZIP)
# The maximal image needs third-party LTO to fit alongside M17 text. Keep the default build's recipe.
MAXIMAL_VARS := LTO=1 LTO_3P=1
# The decoder fits with the existing lend, split duplex off and conventional P25 retained.
MAXIMAL_M17_VARS := CONFIG_M17_STATIC_CODEC=n CONFIG_HOTSPOT_SPLIT=n CONFIG_P25_TRUNK=n
# Left out of tools/ci.sh's maximal configuration: PPP stands in for the USB network adapter on UART-only radios
# (docs/spec/ppp.md), and this one has the adapter; the APRS iGate is off by default (above); French and Italian, off
# by default, so that the maximal build keeps satellite tracking and M17 and still fits the app region (both build in
# the other boards' maximal configurations); Chinese stays out too (its glyph table does not fit beside the rest). The
# split duplex repeater is the one hotspot feature Fusion's RAM gives up (below), so the maximal build leaves it off
# rather than failing the region (measured 2026-11-29), and Spanish with it (measured 2026-12-01)
MAXIMAL_SKIP := NET_PPP APRS_IGATE LANG_FR LANG_PT LANG_IT LANG_DEFAULT_IT LANG_ZH LANG_DEFAULT_ZH HOTSPOT_SPLIT LANG_ES LANG_DEFAULT_ES

# What the radio's hardware can't do, one switch per line with the reason (tools/boards.py checks there is one;
# docs/build-config.md, "Unsupported, not written, unconfirmed"): ci's maximal configuration leaves these off
BOARD_UNSUPPORTED += FONT_XL	# the 160x120 panel is too small for the large font (it is for 240 px and wider)
BOARD_UNSUPPORTED += FONT_BIG	# the 9x18 font is drawn only on panels 220 px and wider; this one is 160x120
CONFIG_AM_RX ?= n
BOARD_UNSUPPORTED += AM_RX	# no air band receiver: the AT1846S is FM only (docs/spec/airband-and-broadcast.md)
CONFIG_BCAST_FM ?= n
BOARD_UNSUPPORTED += BCAST_FM	# no broadcast receiver (docs/spec/airband-and-broadcast.md)
BOARD_UNSUPPORTED += NAND_STORAGE	# the data flash is a 16 MB SPI NOR (docs/spec/hardware-dm1701.md, the overview)
BOARD_UNSUPPORTED += VIBRATE	# no vibration motor (docs/user/23-radios.md, What the DM-1701 lacks)
BOARD_UNSUPPORTED += BT_PTT	# no Bluetooth module
BOARD_UNSUPPORTED += FAULT_TRACE	# needs a host UART: the host port is USB, and the one UART is the GPS line
# GPS stays on: no module from the factory, but owners fit one on PA10 / PA9 (hardware-dm1701.md 14.2). Detected at run
# time in the background: a radio without one stops listening after 5 s of silence

# Chinese (CONFIG_LANG_ZH, docs/build-config.md): a 12 px cell is the size of the 6x12 font this class already draws
# its words in, so the layout stays as it is in English and no row is lost. The face has two shapes
# (core/ui/cjk_font_data.c, tools/cjkfont.py): the in-image one covers the catalogs' characters and the names list
# (806 glyphs, about 20 KB: any other character draws a box); the data-flash one covers every character GB2312 codes
# (7447, 176 KB) at board.toml [flash.stub] font. The 720 KB region cannot hold the GB2312 shape, so this board's
# Chinese builds read the face from the data flash and burn the blob once with `rfoundry font`.
#
# The full face is not a choice here: this board has the data-flash row for it (board.toml [flash.stub] font), so
# BOARD_CJK_FONT_IN_FLASH makes CONFIG_CJK_FONT_IN_FLASH follow CONFIG_LANG_ZH (config/features.mk). A Chinese build of
# this radio always draws every character GB2312 codes and never falls back to the 806-glyph subset, which showed a box
# for a name outside the catalogs (owner, 2026-12-02: "以后所有的中文都要字库支持"). The subset shape stays in the
# generated file for boards that do carry it in their image; this one has the room in its data flash and not in its app
# region. A user still has to write the blob: `rfoundry prepare` does the image and the blob together, and refuses a
# font whose character count is not this build's (tools/rfoundry, docs/user/02b-chinese-pack.md)
BOARD_CJK_FONT_IN_FLASH := y
CONFIG_CJK_CELL ?= 12
# Pinyin input for a Chinese build (owner, 2026-12-03): its tables are 32 KB and go in the data flash row
# after the glyph bitmaps (board.toml [flash.stub] pinyin), so the application region pays only the search
# code. Both follow CONFIG_LANG_ZH: an English build carries neither the face nor the tables
CONFIG_PINYIN ?= $(CONFIG_LANG_ZH)
CONFIG_PINYIN_IN_FLASH ?= $(CONFIG_PINYIN)

# The boot splash stays up 2.5 s here, against the 1 s default (config/features.mk CONFIG_SPLASH_MS). This board's
# start-up is slower than the others on the platform: the AT1846S asks for 360 ms of datasheet waits in its own init and
# the HR_C6000 for another 12 ms before the first access, both of which run before the radio core is up. With the
# default the first screen was drawn while that was still settling and came out wrong until the next redraw. The wait is
# a plain one: the splash is up before any of it, so the user sees the panel lit for the whole start-up and a key
# pressed then is dropped rather than acted on (core/ui/ui.c, SPLASH_MS)
CONFIG_SPLASH_MS ?= 2500

BOARD_NOT_WRITTEN += DSTAR	# GMSK, and this board has no flat FM transmit tap (docs/spec/dstar-modem.md 1.1)
BOARD_NOT_WRITTEN += YSF_VW	# Voice FR wants the flat tap's full-rate voice path; not written here either

# Fusion is on by default: this board reaches C4FM through its HR_C6000's FM copy, not the flat FM tap Fusion's first
# route needs (docs/spec/ysf-modem.md 1.7), so CONFIG_YSF_AIR carries it. The boards on this platform's shared
# boards/uv380_family glue have had the same route checked both ways on air (docs/testing/ysf-bench.md); not yet
# checked on this radio. It costs about 2.5 KB of flash and 2.5 KB of RAM this radio has little of, so the split duplex
# repeater the hotspot can run is what goes: it needs two radios, and it is the one hotspot feature this board loses.
# 707,380 B of the 720 KB region and 128,848 B of RAM (measured 2026-11-28). A Chinese build with Fusion needs
# CONFIG_SATELLITE_TLE off too: 744,160 B with it on (6,880 B over), 718,480 B with it off.
#
# Follows CONFIG_DMR, not a plain y: Fusion runs on DMR's vocoder and modem, so features.mk refuses YSF without it. A
# build with DMR off (ci's no-DMR, fm-minimal) still gets a YSF of n from here rather than a stop in the makefile
CONFIG_YSF ?= $(CONFIG_DMR)
CONFIG_YSF_AIR ?= $(CONFIG_YSF)
CONFIG_HOTSPOT_SPLIT ?= n
# The hotspot is off (owner, 2026-12-03): this radio is a handheld on the air, and the room it takes is what the
# Chinese release gives to pinyin (its tables in the data flash, its search tables in the application region). It
# still builds when a custom build asks for it: CONFIG_HOTSPOT=y. Not BOARD_UNSUPPORTED (the hardware can) and not
# BOARD_NOT_WRITTEN (the code is written and works on this board's chip)
CONFIG_HOTSPOT ?= n
BOARD_DEFAULT_OFF += HOTSPOT	# works; the default build leaves it out (pinyin's room)

# M17 voice and Fusion in one image (VARIANT=radioamador): the APRS state (4.6 KB) moves to main RAM, which has room
# here, so that the RTOS heap in the CCM keeps its margin with M17's codec running (core/aprs/aprs.c)
ifeq ($(CONFIG_M17_VOICE)$(CONFIG_YSF),yy)
MCU_DEFS += -DAPRS_STATE_MAIN_RAM=1
endif
