# SPDX-License-Identifier: BSD-3-Clause

ifeq ($(CONFIG_SOC_AMD_VERMEER),y)

# Beware that all-y also adds the compilation unit to verstage on PSP
all-y		+= aoac.c
all-y		+= i2c.c

# all_x86-y adds the compilation unit to all stages that run on the x86 cores
all_x86-y	+= ../picasso/gpio.c
all_x86-y	+= ../picasso/uart.c

bootblock-y	+= ../picasso/early_fch.c

romstage-y	+= romstage.c

ramstage-y	+= acpi.c
ramstage-y	+= ap_reset.S
ramstage-y	+= apob.c
ramstage-y	+= chip.c
ramstage-y	+= cppc.c
ramstage-y	+= cpu.c
ramstage-y	+= dmi.c
ramstage-y	+= dxio.c
ramstage-y	+= fch.c
ramstage-y	+= mca.c
ramstage-y	+= ../cezanne/mca.c
ramstage-y	+= memmap.c
ramstage-y	+= mp.c
ramstage-y	+= nbio.c
ramstage-y	+= pci_windows.c
ramstage-y	+= pcie.c
ramstage-y	+= power.c
ramstage-y	+= root_complex.c

smm-y		+= ../picasso/gpio.c
smm-y		+= root_complex.c
smm-y		+= smihandler.c
smm-$(CONFIG_DEBUG_SMI) += ../picasso/uart.c

CPPFLAGS_common += -I$(src)/soc/amd/vermeer/include
CPPFLAGS_common += -I$(src)/soc/amd/vermeer/acpi
# The FCH and the pins are the same as on Picasso.
CPPFLAGS_common += -I$(src)/soc/amd/picasso/include
CPPFLAGS_common += -I$(src)/soc/amd/picasso/acpi

endif
