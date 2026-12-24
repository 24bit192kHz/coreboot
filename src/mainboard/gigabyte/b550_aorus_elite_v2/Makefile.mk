## SPDX-License-Identifier: GPL-2.0-only

bootblock-y += bootblock.c

ramstage-y += mainboard.c
ramstage-y += ports.c
ramstage-y += vrm.c

subdirs-$(CONFIG_B550_DUAL) += dual
