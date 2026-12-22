# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
## title: Radioamador
## summary: Amateur radio only, with every amateur digital voice mode: M17 voice and Fusion (C4FM) with the YSF
## summary: Rooms beside DMR, P25 and NXDN. Leaves out trunking and the other business features.
##
## A release variant (make VARIANT=radioamador), asked for on the DM-1701 by PY1PHS (2026-12-13): the room the business
## features take is what lets M17 voice and Fusion fit in one image. Everything config/variants/amateur.mk leaves out,
## plus trunking, the IP gateway and emergency signalling; and, unlike the other variants, three modes turned on. The
## GPS is off: no DM-1701 has the module from the factory. A build for a radio with one fitted adds CONFIG_GPS=y
## (and CONFIG_GPS_SKY=y for the satellite view) on the command line, which wins over this file.

# Encryption that hides the meaning of a message isn't allowed on the amateur bands in most countries
CONFIG_DMR_PRIVACY ?= n
CONFIG_NXDN_SCRAMBLER ?= n
# AES-256 voice encryption, for the same reason
CONFIG_DMR_AES ?= n
# Motorola text message format: business radio fleets and dispatch software
CONFIG_DMR_TMS ?= n
# Registration with a presence server: dispatch systems
CONFIG_DMR_ARS ?= n
# Location request and response for dispatch software (APRS covers positions on the amateur bands)
CONFIG_DMR_LRRP ?= n
# Control station mode for PC dispatch software
CONFIG_DMR_CONTROL_STATION ?= n
# Network management for fleets of radios
CONFIG_SNMP ?= n
# DMR Tier III trunked systems are business and public-safety networks, and so is P25 trunking (receive only here)
CONFIG_DMR_TRUNK ?= n
CONFIG_DMR_TRUNK_TX ?= n
CONFIG_P25_TRUNK ?= n
# The DMR IP gateway links a radio fleet to an IP network over PPP or the USB network adapter
CONFIG_DMR_IP_GATEWAY ?= n
# PPP is the gateway's link on radios with a serial port only (the USB network adapter stays, for the PC tools)
CONFIG_NET_PPP ?= n
# Emergency alarm and call: a dispatcher's feature, with no one listening for it on the amateur bands
CONFIG_DMR_EMERGENCY ?= n
# No DM-1701 has a GPS module from the factory: the radioamador-gps image is the one for a radio with one fitted
CONFIG_GPS ?= n
CONFIG_GPS_SKY ?= n
# On: M17 voice (the CPU runs at 144 MHz while its codec works) and Fusion with the YSF Rooms
CONFIG_M17 ?= y
CONFIG_M17_VOICE ?= y
CONFIG_YSF ?= y
