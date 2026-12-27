// license: BSD-3-Clause
// copyright-holders: FairPlay137, wtvemac

// Description here

#ifndef MAME_WEBTV_SPOT_ASIC_H
#define MAME_WEBTV_SPOT_ASIC_H

#pragma once

#include "diserial.h"
#include "bus/rs232/rs232.h"
#include "cpu/mips/mips3.h"
#include "wtvdbg.h"
#include "wtvsc.h"
#include "machine/8042kbdc.h"
#include "machine/at_keybc.h"
#include "machine/ds2401.h"
#include "machine/i2cmem.h"
#include "machine/ins8250.h"
#include "sound.h"
#include "speaker.h"
#include "machine/watchdog.h"
#include "wtvir.h"

//
// The CHIPID value is accessed via the 0x04000000 SPOT register.
// The value is stored internally in the SPOT.
//
// ASIC type ID
constexpr uint32_t CHIPID_ASIC_SHIFT      = 24;
constexpr uint32_t CHIPID_ASIC_MASK       = 0xff << CHIPID_ASIC_SHIFT;
constexpr uint32_t CHIPID_ASIC_SPOT       = 0x00 << CHIPID_ASIC_SHIFT;
constexpr uint32_t CHIPID_ASIC_FIDO1      = 0x01 << CHIPID_ASIC_SHIFT; // The firmware calls this SPOT version 4 when the revision is 0
constexpr uint32_t CHIPID_ASIC_FIDO2      = 0x02 << CHIPID_ASIC_SHIFT; // The firmware calls this SPOT version 5 when the revision is 0
// ASIC revision. Starts at 0 and counts up.
constexpr uint32_t CHIPID_REV_SHIFT       = 20;
constexpr uint32_t CHIPID_REV_MASK        = 0x0f << CHIPID_REV_SHIFT;
// ASIC fab company
constexpr uint32_t CHIPID_FAB_SHIFT       = 16;
constexpr uint32_t CHIPID_FAB_MASK        = 0x0f << CHIPID_FAB_SHIFT;
constexpr uint32_t CHIPID_FAB_CHIPEXPRESS = 0x00 << CHIPID_FAB_SHIFT;
constexpr uint32_t CHIPID_FAB_NEC         = 0x01 << CHIPID_FAB_SHIFT;
constexpr uint32_t CHIPID_FAB_TOSHIBA     = 0x02 << CHIPID_FAB_SHIFT;
consteval uint32_t make_chipid(uint32_t asic, uint32_t rev, uint32_t fab)
{
	if (asic & ~CHIPID_ASIC_MASK)
		throw "bad CHIPID_ASIC!";
	else if (rev > (CHIPID_REV_MASK >> CHIPID_REV_SHIFT))
		throw "bad CHIPID_REV!";
	else if (fab & ~CHIPID_FAB_MASK)
		throw "bad CHIPID_FAB!";
	else
		return asic | (rev << CHIPID_REV_SHIFT) | fab;
}


//
// The SYSCONFIG value is accessed via the 0x04001000 SPOT register.
// The value is set/latched via strapping resistors on the board connected to the ROM bus's 32 data pins (16 on ROM bank 0, 16 on ROM bank 1). Verified via tracing the original classic board with a multimeter (I don't have a schematic)
// These are default ROM data pin levels and are probably read early in the SPOT bringup. The ROM chips otherwise drives the value of these pins.
// Pulling a pin high (5v) will set the bit to 1, pulling it low (gnd) will set the bit to 0.
//
// The resistors for these are between the ROM chips and the closest board edge (WebTV port edge)
//
// ROM bank 0 type. R0581
constexpr uint32_t SYSCONFIG_ROMTYP0_MASKROM   = 1 << 31;
constexpr uint32_t SYSCONFIG_ROMTYP0_FLSHROM   = 0 << 31;
// ROM bank 0 mode. R0580
constexpr uint32_t SYSCONFIG_ROMMODE0_PAGED    = 1 << 30;
constexpr uint32_t SYSCONFIG_ROMMODE0_NONPAGED = 0 << 30;
// ROM bank 0 speed values in SYSCONFIG_ROMSPD_*. R0578+R0579
constexpr uint32_t SYSCONFIG_ROMSPD0_SHIFT     = 28; // ROM bank 0 speed. Uses SYSCONFIG_ROMSPD_*
constexpr uint32_t SYSCONFIG_ROMSPD0_MASK      = 0x03 << SYSCONFIG_ROMSPD0_SHIFT;
//
// ROM bank 1 type. R0577
constexpr uint32_t SYSCONFIG_ROMTYP1_MASKROM   = 1 << 27;
constexpr uint32_t SYSCONFIG_ROMTYP1_FLSHROM   = 0 << 27;
// ROM bank 1 mode. R0576
constexpr uint32_t SYSCONFIG_ROMMODE1_PAGED    = 1 << 26;
constexpr uint32_t SYSCONFIG_ROMMODE1_NONPAGED = 0 << 26;
// ROM bank 1 speed values in SYSCONFIG_ROMSPD_*. R0574+R0575
constexpr uint32_t SYSCONFIG_ROMSPD1_SHIFT     = 24;
constexpr uint32_t SYSCONFIG_ROMSPD1_MASK      = 0x03 << SYSCONFIG_ROMSPD1_SHIFT;
//
// ROM speeds as [initial access]_[page access]
constexpr uint32_t SYSCONFIG_ROMSPD_200_100    = 0x00; // 200ns/100ns
constexpr uint32_t SYSCONFIG_ROMSPD_100_50     = 0x01; // 100ns/50ns
constexpr uint32_t SYSCONFIG_ROMSPD_90_45      = 0x02; // 90ns/45ns
constexpr uint32_t SYSCONFIG_ROMSPD_120_60     = 0x03; // 120ns/60ns
//
// Memory speed. Used to set memory timing. R0572+R0573
constexpr uint32_t SYSCONFIG_MEMSPD_SHIFT      = 22; // SGRAM speed
constexpr uint32_t SYSCONFIG_MEMSPD_MASK       = 0x03 << SYSCONFIG_MEMSPD_SHIFT;
constexpr uint32_t SYSCONFIG_MEMSPD_100MHZ     = 0x00 << SYSCONFIG_MEMSPD_SHIFT;
constexpr uint32_t SYSCONFIG_MEMSPD_66MHZ      = 0x01 << SYSCONFIG_MEMSPD_SHIFT;
constexpr uint32_t SYSCONFIG_MEMSPD_77MHZ      = 0x02 << SYSCONFIG_MEMSPD_SHIFT;
constexpr uint32_t SYSCONFIG_MEMSPD_83MHZ      = 0x03 << SYSCONFIG_MEMSPD_SHIFT;
// SGRAM memory vendor. Used to set memory timing. R0570+R0571
constexpr uint32_t SYSCONFIG_MEMVEND_SHIFT     = 20;
constexpr uint32_t SYSCONFIG_MEMVEND_MASK      = 0x03 << SYSCONFIG_MEMVEND_SHIFT;
constexpr uint32_t SYSCONFIG_MEMVEND_OTHER     = 0x00 << SYSCONFIG_MEMVEND_SHIFT;
constexpr uint32_t SYSCONFIG_MEMVEND_SAMSUNG   = 0x01 << SYSCONFIG_MEMVEND_SHIFT;
constexpr uint32_t SYSCONFIG_MEMVEND_FUJITSU   = 0x02 << SYSCONFIG_MEMVEND_SHIFT;
constexpr uint32_t SYSCONFIG_MEMVEND_NEC       = 0x03 << SYSCONFIG_MEMVEND_SHIFT;
// Audio DAC type. R0568+R0569
constexpr uint32_t SYSCONFIG_AUDDACTYP_SHIFT   = 18;
constexpr uint32_t SYSCONFIG_AUDDACTYP_MASK    = 0x03 << SYSCONFIG_AUDDACTYP_SHIFT;
constexpr uint32_t SYSCONFIG_AUDDACTYP_AKM4310 = 0x03 << SYSCONFIG_AUDDACTYP_SHIFT; // AKM4310 or AKM4309
// Clock sources
constexpr uint32_t SYSCONFIG_AUDDACMODE        = 1 << 17; // R0567 Audio DAC clock 0=from SPOT (divided by CHPCNTL_AUDCLKDIV), 1=external
constexpr uint32_t SYSCONFIG_VIDCLKSRC         = 1 << 16; // R0566 Video encoder clock 0=external, 1=from SPOT
// CPU clock multiplier (CPU clock = bus clock * n). R0564+R0565
constexpr uint32_t SYSCONFIG_CPUMULT_SHIFT     = 14;
constexpr uint32_t SYSCONFIG_CPUMULT_MASK      = 0x03 << SYSCONFIG_CPUMULT_SHIFT;
constexpr uint32_t SYSCONFIG_CPUMULT_5X        = 0x00 << SYSCONFIG_CPUMULT_SHIFT;
constexpr uint32_t SYSCONFIG_CPUMULT_4X        = 0x01 << SYSCONFIG_CPUMULT_SHIFT;
constexpr uint32_t SYSCONFIG_CPUMULT_2X        = 0x02 << SYSCONFIG_CPUMULT_SHIFT;
constexpr uint32_t SYSCONFIG_CPUMULT_3X        = 0x03 << SYSCONFIG_CPUMULT_SHIFT;
//
constexpr uint32_t SYSCONFIG_CPUBUFF           = 1 << 13; // R0563 CPU output driver strength 0=83% (doc, marked "double-check") or 100% (diag), 1=50%
constexpr uint32_t SYSCONFIG_RESERVED12        = 1 << 12; // R0562
constexpr uint32_t SYSCONFIG_NTSC              = 1 << 11; // R0561 0=PAL mode (14.75MHz pixel clock), 1=NTSC mode (12.27MHz pixel clock)
// Video encoder. R0559+R0560
constexpr uint32_t SYSCONFIG_VIDENC_SHIFT      = 9;
constexpr uint32_t SYSCONFIG_VIDENC_MASK       = 0x03 << SYSCONFIG_VIDENC_SHIFT;
constexpr uint32_t SYSCONFIG_VIDENC_UNKNOWN    = 0x00 << SYSCONFIG_VIDENC_SHIFT;
constexpr uint32_t SYSCONFIG_VIDENC_BT851      = 0x01 << SYSCONFIG_VIDENC_SHIFT;
constexpr uint32_t SYSCONFIG_VIDENC_BT852      = 0x02 << SYSCONFIG_VIDENC_SHIFT;
constexpr uint32_t SYSCONFIG_VIDENC_SAA7187    = 0x03 << SYSCONFIG_VIDENC_SHIFT; // Philips 7187 or Bt866. The firmware sets this up over I2C @ 0x8c
// Board revision. R0554+R0555+R0556+R0557+R0558
// WebTV_Spot_Programmer_Model.pdf mentions this starts at 0x0f with bits 7:4 and counts down. It seems bit 8 is also used in the AppROM code as BRDREV (expects it to always be 1) so I'm overriding the pdf text with what I see in the ROM code here. Max value 0x0f->0x1f.
// In ROM dumps this is ignored when the SYSCONFIG matches SYSCONFIG_BRDTYP_LC2DEV (3:0 == 0b0011)
constexpr uint32_t SYSCONFIG_BRDREV_SHIFT      = 4;
constexpr uint32_t SYSCONFIG_BRDREV_MASK       = 0x1f << SYSCONFIG_BRDREV_SHIFT;
constexpr uint32_t SYSCONFIG_BRDREV_LC1        = 0x14 << SYSCONFIG_BRDREV_SHIFT;
constexpr uint32_t SYSCONFIG_BRDREV_FCS        = 0x18 << SYSCONFIG_BRDREV_SHIFT;
constexpr uint32_t SYSCONFIG_BRDREV_PHILIPS    = 1 << 5; // 0=made by Sony, 1=made by Philips. Inferred from the AppROM code. Only seems to indicate this when the SSID manufacturer == generic and SYSCONFIG_BRDTYP_FCS is set.
// Board type. R0552+R0553
constexpr uint32_t SYSCONFIG_BRDTYP_SHIFT      = 2;
constexpr uint32_t SYSCONFIG_BRDTYP_MASK       = 0x03 << SYSCONFIG_BRDTYP_SHIFT;
constexpr uint32_t SYSCONFIG_BRDTYP_TRIAL      = 0x02 << SYSCONFIG_BRDTYP_SHIFT;
constexpr uint32_t SYSCONFIG_BRDTYP_FCS        = 0x03 << SYSCONFIG_BRDTYP_SHIFT;
constexpr uint32_t SYSCONFIG_BRDTYP_LC2DEV     = 0x00 << SYSCONFIG_BRDTYP_SHIFT;
//
constexpr uint32_t SYSCONFIG_UNKNOWN1          = 1 << 1; // R0551 noted as reserved in WebTV_Spot_Programmer_Model.pdf. Seems to always be 1.
constexpr uint32_t SYSCONFIG_UNKNOWN0          = 1 << 0; // R0550 noted as reserved in WebTV_Spot_Programmer_Model.pdf. Seems to always be 1. Also, noted as "goober not present" when this is set==1 in the pre-alpha code
//
constexpr uint32_t SYSCONFIG_BF0_BASE = // 0x2becbf8f
	  SYSCONFIG_ROMTYP0_FLSHROM
	| SYSCONFIG_ROMMODE0_NONPAGED
	| (SYSCONFIG_ROMSPD_90_45 << SYSCONFIG_ROMSPD0_SHIFT)
	| SYSCONFIG_ROMTYP1_MASKROM
	| SYSCONFIG_ROMMODE1_NONPAGED
	| (SYSCONFIG_ROMSPD_120_60 << SYSCONFIG_ROMSPD1_SHIFT)
	| SYSCONFIG_MEMSPD_83MHZ
	| SYSCONFIG_MEMVEND_FUJITSU
	| SYSCONFIG_AUDDACTYP_AKM4310
	| SYSCONFIG_CPUMULT_2X
	| SYSCONFIG_CPUBUFF
	| SYSCONFIG_RESERVED12
	| SYSCONFIG_NTSC
	| SYSCONFIG_VIDENC_SAA7187
	| SYSCONFIG_BRDREV_FCS
	| SYSCONFIG_BRDTYP_FCS
	| SYSCONFIG_UNKNOWN1
	| SYSCONFIG_UNKNOWN0;

constexpr uint32_t CHPCNTL_WDENAB_MASK     =  3 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ0     =  0 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ1     =  1 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ2     =  2 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ3     =  3 << 30;
constexpr uint32_t CHPCNTL_AUDCLKDIV_SHIFT = 26;
constexpr uint32_t CHPCNTL_AUDCLKDIV_MASK  = 0x0f << CHPCNTL_AUDCLKDIV_SHIFT;

constexpr uint32_t ERR_F1READ  = 1 << 6; // BUS_FENADDR1 read fence check error
constexpr uint32_t ERR_F1WRITE = 1 << 5; // BUS_FENADDR1 write fence check error
constexpr uint32_t ERR_F2READ  = 1 << 4; // BUS_FENADDR2 read fence check error
constexpr uint32_t ERR_F2WRITE = 1 << 3; // BUS_FENADDR2 write fence check error
constexpr uint32_t ERR_TIMEOUT = 1 << 2; // io timeout error
constexpr uint32_t ERR_OW      = 1 << 0; // double-fault

constexpr uint32_t WATCHDOG_TIMER_USEC = 1000000;

constexpr uint32_t BUS_INT_VIDINT = 1 << 7; // vidUnit interrupt (program should read VID_INTSTAT)
constexpr uint32_t BUS_INT_DEVKBD = 1 << 6; // keyboard IRQ
constexpr uint32_t BUS_INT_DEVMOD = 1 << 5; // modem IRQ
constexpr uint32_t BUS_INT_DEVIR  = 1 << 4; // IR data ready to read
constexpr uint32_t BUS_INT_DEVSMC = 1 << 3; // SmartCard inserted

// DEV_SCCNTL bits. The debug serial port also uses SCCLK as its transmit line.
constexpr uint32_t SCCNTL_SCCLK      = 1 << 5; // SMC_CLK
constexpr uint32_t SCCNTL_SCDATAOEN  = 1 << 4; // drive SMC_DATA with SCDATAO
constexpr uint32_t SCCNTL_SCDATAO    = 1 << 3;
constexpr uint32_t SCCNTL_SCDATAI    = 1 << 2; // SMC_DATA (read-only)
constexpr uint32_t SCCNTL_SCRESET    = 1 << 1; // SMC_RESET
constexpr uint32_t SCCNTL_SCINSERT   = 1 << 0; // SMC_INSERT (read-only)
constexpr uint32_t SCCNTL_OUTPUTS    = SCCNTL_SCCLK | SCCNTL_SCDATAOEN | SCCNTL_SCDATAO | SCCNTL_SCRESET;
constexpr uint32_t BUS_INT_AUDDMA = 1 << 2; // audUnit DMA completion

// These are guessed pixel clocks. They were chosen because they cause expected behaviour in emulation.

constexpr uint32_t NTSC_SCREEN_XTAL    = 18393540; // Pixel clock. 480 lines and 640 "pixes" per line @ 60Hz
constexpr uint32_t NTSC_SCREEN_HTOTAL  = 640;      // Total pixels per line (total screen width)
constexpr uint32_t NTSC_SCREEN_HSTART  = 40;       // How many pixel before the active screen starts
constexpr uint32_t NTSC_SCREEN_HSIZE   = 560;      // How many pixels to draw (active screen width)
constexpr uint32_t NTSC_SCREEN_HBSTART = 640;      // How many pixels before the blanking interval starts
constexpr uint32_t NTSC_SCREEN_VTOTAL  = 480;      // Total lines (total screen height)
constexpr uint32_t NTSC_SCREEN_VSTART  = 30;       // How many lines before the active screen starts
constexpr uint32_t NTSC_SCREEN_VSIZE   = 420;      // How many lines to draw (active screen height)
constexpr uint32_t NTSC_SCREEN_VBSTART = 480;      // How many lines before the blanking interval starts

constexpr uint32_t PAL_SCREEN_XTAL    = 21465500; // Pixel clock. 560 lines and 768 "pixes" per line @ 50Hz
constexpr uint32_t PAL_SCREEN_HTOTAL  = 768;      // Total pixels per line (total screen width)
constexpr uint32_t PAL_SCREEN_HSTART  = 72;       // How many pixel before the active screen starts
constexpr uint32_t PAL_SCREEN_HSIZE   = 624;      // How many pixels to draw (active screen width)
constexpr uint32_t PAL_SCREEN_HBSTART = 768;      // How many pixels before the blanking interval starts
constexpr uint32_t PAL_SCREEN_VTOTAL  = 560;      // Total lines (total screen height)
constexpr uint32_t PAL_SCREEN_VSTART  = 40;       // How many lines before the active screen starts
constexpr uint32_t PAL_SCREEN_VSIZE   = 480;      // How many lines to draw (active screen height)
constexpr uint32_t PAL_SCREEN_VBSTART = 560;      // How many lines before the blanking interval starts

constexpr uint32_t VID_DEFAULT_XTAL    = NTSC_SCREEN_XTAL;
constexpr uint32_t VID_DEFAULT_HTOTAL  = NTSC_SCREEN_HTOTAL;
constexpr uint32_t VID_DEFAULT_HSTART  = NTSC_SCREEN_HSTART;
constexpr uint32_t VID_DEFAULT_HBSTART = NTSC_SCREEN_HBSTART;
constexpr uint32_t VID_DEFAULT_HSIZE   = NTSC_SCREEN_HSIZE;
constexpr uint32_t VID_DEFAULT_VTOTAL  = NTSC_SCREEN_VTOTAL;
constexpr uint32_t VID_DEFAULT_VSTART  = NTSC_SCREEN_VSTART;
constexpr uint32_t VID_DEFAULT_VBSTART = NTSC_SCREEN_VBSTART;
constexpr uint32_t VID_DEFAULT_VSIZE   = NTSC_SCREEN_VSIZE;
// This is always 0x77 on SPOT for some reason (even on hardware)
// This is needed to correct the HSTART value.
constexpr uint32_t VID_HSTART_OFFSET  = 0x77;
constexpr uint32_t VID_VSTART_OFFSET  = 0x00;

constexpr uint16_t VID_Y_BLACK         = 0x10;
constexpr uint16_t VID_Y_WHITE         = 0xeb;
constexpr uint16_t VID_Y_RANGE         = (VID_Y_WHITE - VID_Y_BLACK);
constexpr uint16_t VID_UV_OFFSET       = 0x80;
constexpr uint8_t  VID_BYTES_PER_PIXEL = 2;
constexpr uint32_t VID_DEFAULT_COLOR   = (VID_Y_BLACK << 0x10) | (VID_UV_OFFSET << 0x08) | VID_UV_OFFSET;

constexpr uint32_t VID_INT_FIDO   = 1 << 6; // TODO: docs don't have info on FIDO mode! figure this out!
constexpr uint32_t VID_INT_VSYNCE = 1 << 5; // even field VSYNC
constexpr uint32_t VID_INT_VSYNCO = 1 << 4; // odd field VSYNC
constexpr uint32_t VID_INT_HSYNC  = 1 << 3; // HSYNC on line specified by VID_HINTLINE
constexpr uint32_t VID_INT_DMA    = 1 << 2; // vidUnit DMA completion

constexpr uint32_t VID_FCNTL_UVSELSWAP  = 1 << 7; // UV is swapped. 1=YCbYCr, 0=YCrYCb
constexpr uint32_t VID_FCNTL_CRCBINVERT = 1 << 6; // invert MSB Cb and Cb
constexpr uint32_t VID_FCNTL_FIDO       = 1 << 5; // enable FIDO mode. details unknown
constexpr uint32_t VID_FCNTL_GAMMA      = 1 << 4; // enable gamma correction
constexpr uint32_t VID_FCNTL_BLNKCOLEN  = 1 << 3; // enable VID_BLANK color
constexpr uint32_t VID_FCNTL_INTERLACE  = 1 << 2; // interlaced video enabled
constexpr uint32_t VID_FCNTL_PAL        = 1 << 1; // PAL mode enabled
constexpr uint32_t VID_FCNTL_VIDENAB    = 1 << 0; // video output enable

constexpr uint32_t VID_DMACNTL_ITRLEN = 1 << 3; // interlaced video in DMA channel
constexpr uint32_t VID_DMACNTL_DMAEN  = 1 << 2; // DMA channel enabled
constexpr uint32_t VID_DMACNTL_NV     = 1 << 1; // DMA next registers are valid
constexpr uint32_t VID_DMACNTL_NVF    = 1 << 0; // DMA next registers are always valid

constexpr uint32_t AUD_CONFIG_16BIT_STEREO = 0;
constexpr uint32_t AUD_CONFIG_16BIT_MONO   = 1;
constexpr uint32_t AUD_CONFIG_8BIT_STEREO  = 2;
constexpr uint32_t AUD_CONFIG_8BIT_MONO    = 3;

constexpr uint32_t AUD_DEFAULT_CLK = 44100;
constexpr float    AUD_OUTPUT_GAIN = 1.0;

constexpr uint32_t AUD_DMACNTL_DMAEN  = 1 << 2; // audUnit DMA channel enabled
constexpr uint32_t AUD_DMACNTL_NV     = 1 << 1; // audUnit DMA next registers are valid
constexpr uint32_t AUD_DMACNTL_NVF    = 1 << 0; // audUnit DMA next registers are always valid

constexpr uint32_t NVCNTL_SCL      = 1 << 3;
constexpr uint32_t NVCNTL_WRITE_EN = 1 << 2;
constexpr uint32_t NVCNTL_SDA_W    = 1 << 1;
constexpr uint32_t NVCNTL_SDA_R    = 1 << 0;

constexpr uint8_t  INS8250_LSR_TSRE = 0x40;
constexpr uint8_t  INS8250_LSR_THRE = 0x20;
constexpr uint16_t MBUFF_MAX_SIZE   = 0x800;
constexpr uint16_t MBUFF_FLUSH_TIME = 100;  // time is in microseconds

constexpr uint8_t SSID_STATE_IDLE               = 0x0;
constexpr uint8_t SSID_STATE_RESET              = 0x1;
constexpr uint8_t SSID_STATE_PRESENCE           = 0x2;
constexpr uint8_t SSID_STATE_COMMAND            = 0x3;
constexpr uint8_t SSID_STATE_READROM            = 0x4;
constexpr uint8_t SSID_STATE_READROM_PULSESTART = 0x5;
constexpr uint8_t SSID_STATE_READROM_PULSEEND   = 0x6;
constexpr uint8_t SSID_STATE_READROM_BIT        = 0x7;

class spot_asic_device : public device_t, public device_serial_interface, public device_video_interface, public device_sound_interface
{

public:

	static constexpr uint32_t AUDIO_FADE_WINDOW = AUD_DEFAULT_CLK / 14;

	spot_asic_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0, uint32_t chip_id = 0, uint32_t sys_config = 0);

	void map(address_map &map);
	void bus_unit_map(address_map &map);
	void rom_unit_map(address_map &map);
	void aud_unit_map(address_map &map);
	void vid_unit_map(address_map &map);
	void dev_unit_map(address_map &map);
	void mem_unit_map(address_map &map);

	template <typename T> void set_serial_id(T &&tag) { m_serial_id.set_tag(std::forward<T>(tag)); }

	auto sda_r_callback() { return m_iic_sda_in_cb.bind(); }
	auto sda_w_callback() { return m_iic_sda_out_cb.bind(); }

	bool screen_to_frame(int32_t screen_x, int32_t screen_y, int32_t &frame_x, int32_t &frame_y, const rectangle &guest_viewport) const;

	uint8_t sda_r();
	void sda_w(uint8_t state);
	uint8_t scl_r();
	void scl_w(uint8_t state);

	// A WebTV Port access got no answer (empty slot)
	void wtvport_timeout(offs_t address, bool write);

protected:

	virtual void device_add_mconfig(machine_config &config) override;
	virtual void device_start() override;
	virtual void device_reset() override;
	virtual void device_stop() override;
	virtual void sound_stream_update(sound_stream &stream) override;

	uint32_t m_chip_id = 0x01010000;
	uint32_t m_sys_config = 0x00000000;

	uint32_t m_chpcntl;
	uint8_t m_wdenable;

	uint32_t m_fence1_addr;
	uint32_t m_fence1_mask;
	uint32_t m_fence2_addr;
	uint32_t m_fence2_mask;

	uint8_t m_intenable;
	uint8_t m_intstat;

	uint8_t m_errenable;
	uint8_t m_errstat;
	uint32_t m_erraddr;

	uint16_t m_timeout_count;
	uint16_t m_timeout_compare;

	uint32_t m_memcntl;
	uint32_t m_memrefcnt;
	uint32_t m_memdata;
	uint32_t m_memcmd;
	uint32_t m_memtiming;

	uint8_t m_iiccntl;
	uint8_t m_iic_sda;
	uint8_t m_iic_scl;

	uint32_t m_ledstate;

	uint8_t m_fcntl;

	uint32_t m_vid_nstart;
	uint32_t m_vid_nsize;
	uint32_t m_vid_dmacntl;
	uint32_t m_vid_hstart;
	uint32_t m_vid_hsize;
	uint32_t m_vid_vstart;
	uint32_t m_vid_vsize;
	uint8_t m_vid_fcntl;
	uint32_t m_vid_blank_color;
	uint32_t m_vid_cstart;
	uint32_t m_vid_csize;
	uint32_t m_vid_ccnt;
	uint32_t m_vid_cline;
	uint32_t m_vid_hintline;
	uint32_t m_vid_intenable;
	uint32_t m_vid_intstat;

	// Values set from software are corrected then stored here to draw the actual screen.
	uint32_t m_vid_draw_nstart;
	uint32_t m_vid_draw_hstart;
	uint32_t m_vid_draw_hsize;
	uint32_t m_vid_draw_vstart;
	uint32_t m_vid_draw_vsize;
	uint32_t m_cached_blank_rgb32[2];

	struct vid_tables
	{
		static constexpr int32_t CLAMP_BIAS = 512;

		int16_t y[256];
		int16_t cr_r[256];
		int16_t cb_b[256];
		uint32_t clamp_r[1024];
		uint32_t clamp_g[1024];
		uint32_t clamp_b[1024];

		vid_tables()
		{
			for (int32_t i = 0; i < 256; i++)
			{
				y[i] = ((((i - VID_Y_BLACK) << 8) + VID_UV_OFFSET) / VID_Y_RANGE);
				cr_r[i] = ((0x166 * (i - VID_UV_OFFSET)) + VID_UV_OFFSET) >> 8;
				cb_b[i] = ((0x1C7 * (i - VID_UV_OFFSET)) + VID_UV_OFFSET) >> 8;
			}

			for (int32_t i = 0; i < 1024; i++)
			{
				uint32_t c = std::clamp(i - CLAMP_BIAS, 0x00, 0xff);
				clamp_r[i] = c << 0x10;
				clamp_g[i] = c << 0x08;
				clamp_b[i] = c << 0x00;
			}
		}
	};

	static inline const vid_tables s_vid_tables;

	struct vid_frame_state
	{
		uint32_t screen_width;
		uint32_t screen_height;
		bool screen_enabled;
		uint32_t draw_hstart;
		uint32_t draw_hsize;
		uint32_t draw_vstart;
		uint32_t draw_vsize;
		uint32_t blank_rgb32[2];
		uint32_t nstart;
		uint32_t nsize;
		uint32_t draw_nstart;
		uint32_t dmacntl;
		uint32_t fcntl;

		bool operator==(const vid_frame_state &) const = default;
	};

	static constexpr size_t VID_FRAME_CACHE_MAX_WORDS = 0x80000;
	std::vector<uint32_t> m_vid_frame_snapshot;
	vid_frame_state m_vid_frame_state;
	uint32_t m_vid_frame_ccnt = 0;
	bool m_vid_frame_valid = false;
	std::string m_vid_debug_summary;

	int16_t m_aud_lsample;
	int16_t m_aud_rsample;
	uint32_t m_aud_max_sval;
	uint32_t m_aud_fade_step_idx;
	bool m_aud_fade_enabled;

	uint8_t m_aud_clkdiv;
	uint32_t m_aud_ocstart;
	uint32_t m_aud_ocsize;
	uint32_t m_aud_ocend;
	uint32_t m_aud_occonfig;
	uint32_t m_aud_occnt;
	bool m_aud_ocvalid;
	uint32_t m_aud_onstart;
	uint32_t m_aud_onsize;
	uint32_t m_aud_onconfig;
	uint32_t m_aud_odmacntl;

	uint32_t m_rom_cntl0;
	uint32_t m_rom_cntl1;

	uint32_t dev_idcntl;
	uint8_t dev_id_state;
	uint8_t dev_id_bit;
	uint8_t dev_id_bitidx;

	uint8_t modem_txbuff[MBUFF_MAX_SIZE];
	uint32_t modem_txbuff_size;
	uint32_t modem_txbuff_index;

	uint32_t m_sccntl;
	bool m_sc_inserted;

private:

	typedef union {
		uint32_t val;
		struct {
			int16_t left;
			int16_t right;
		} stereo16;
		struct {
			int8_t left;
			int8_t lblk;
			int8_t right;
			int8_t rblk;
		} stereo8;
	} sample_t;

	required_device<mips3_device> m_hostcpu;
	required_shared_ptr<uint32_t> m_hostram;
	required_device<ds2401_device> m_serial_id;
	required_device<kbdc8042_device> m_kbdc;
	required_device<wtvir_decoder_device> m_ir;
	required_device<at_keyboard_device> m_kbd;
	required_device<screen_device> m_screen;

	sound_stream *m_aud_stream;
	required_device<speaker_device> m_lspeaker;
	required_device<speaker_device> m_rspeaker;

	required_device<ns16550_device> m_modem_uart;

	required_device<wtvdbg_rs232_device> m_debug_uart;
	required_device<wtvsc_device> m_main_sc; // replaces the debug port on the Smart Card connector when mounted
	required_device<watchdog_timer_device> m_watchdog;

	output_finder<> m_power_led;
	output_finder<> m_connect_led;
	output_finder<> m_message_led;

	devcb_read8 m_iic_sda_in_cb;
	devcb_write8 m_iic_sda_out_cb;

	emu_timer *play_aout_timer = nullptr;
	TIMER_CALLBACK_MEMBER(play_aout_samples);

	emu_timer *modem_buffer_timer = nullptr;
	TIMER_CALLBACK_MEMBER(flush_modem_buffer);

	emu_timer *m_sc_timer = nullptr;
	TIMER_CALLBACK_MEMBER(sc_tick);

	void main_sc_mounted(int state);
	void update_sc_insert();

	void irq_uart_w(int state);
	void vblank_irq(int state);
	void irq_ir_w(int state);
	void irq_keyboard_w(int state);
	void irq_smartcard_w(int state);
	void irq_audio_w(int state);
	void irq_modem_w(int state);

	void set_bus_irq(uint8_t mask, int state);
	void set_vid_irq(uint8_t mask, int state);

	void validate_active_area();
	void adjust_audio_update_rate();
	void set_aout_clock(uint32_t clock);
	void spot_update_cycle_counting();
	void watchdog_enable(int state);

	void cache_blank_rgb32();
	void blank_fill(uint32_t **dest, uint32_t count, bool update_cursor = false);
	void draw422(uint32_t in, uint32_t **out);

	inline void vid_draw_line(const uint32_t *in, uint32_t words, uint32_t *out);
	uint32_t vid_line_scale() const;
	uint32_t vid_buffer_offset(uint32_t frame_line, uint32_t frame_lines, uint32_t line_bytes) const;
	uint32_t screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect);

	/* busUnit registers */

	uint32_t reg_0000_r();          // BUS_CHIPID (read-only)
	uint32_t reg_0004_r();          // BUS_CHPCNTL (read)
	void reg_0004_w(uint32_t data); // BUS_CHPCNTL (write)
	uint32_t reg_0008_r();          // BUS_INTSTAT (read)
	void reg_0108_w(uint32_t data); // BUS_INTSTAT (clear)
	uint32_t reg_000c_r();          // BUS_INTEN (read)
	void reg_000c_w(uint32_t data); // BUS_INTEN (set)
	uint32_t reg_010c_r();          // BUS_INTEN (read)
	void reg_010c_w(uint32_t data); // BUS_INTEN (clear)
	uint32_t reg_0010_r();          // BUS_ERRSTAT (read)
	uint32_t reg_0110_r();          // BUS_ERRSTAT (read)
	void reg_0110_w(uint32_t data); // BUS_ERRSTAT (clear)
	uint32_t reg_0014_r();          // BUS_ERREN_S (read)
	void reg_0014_w(uint32_t data); // BUS_ERREN_S (write)
	uint32_t reg_0114_r();          // BUS_ERREN_C (read)
	void reg_0114_w(uint32_t data); // BUS_ERREN_C (clear)
	uint32_t reg_0018_r();          // BUS_ERRADDR (read-only)
	void reg_0118_w(uint32_t data); // BUS_WDREG_C (clear)
	uint32_t reg_001c_r();          // BUS_FENADDR1 (read)
	void reg_001c_w(uint32_t data); // BUS_FENADDR1 (write)
	uint32_t reg_0020_r();          // BUS_FENMASK1 (read)
	void reg_0020_w(uint32_t data); // BUS_FENMASK1 (write)
	uint32_t reg_0024_r();          // BUS_FENADDR1 (read)
	void reg_0024_w(uint32_t data); // BUS_FENADDR1 (write)
	uint32_t reg_0028_r();          // BUS_FENMASK2 (read)
	void reg_0028_w(uint32_t data); // BUS_FENMASK2 (write)

	/* romUnit registers */

	uint32_t reg_1000_r();          // ROM_SYSCONF (read-only)
	uint32_t reg_1004_r();          // ROM_CNTL0 (read)
	void reg_1004_w(uint32_t data); // ROM_CNTL0 (write)
	uint32_t reg_1008_r();          // ROM_CNTL1 (read)
	void reg_1008_w(uint32_t data); // ROM_CNTL1 (write)

	/* audUnit registers */

	uint32_t reg_2000_r();          // AUD_CSTART (read-only)
	uint32_t reg_2004_r();          // AUD_CSIZE (read-only)
	uint32_t reg_2008_r();          // AUD_CCONFIG (read)
	void reg_2008_w(uint32_t data); // AUD_CCONFIG (write)
	uint32_t reg_200c_r();          // AUD_CCNT (read-only)
	uint32_t reg_2010_r();          // AUD_NSTART (read)
	void reg_2010_w(uint32_t data); // AUD_NSTART (write)
	uint32_t reg_2014_r();          // AUD_NSIZE (read)
	void reg_2014_w(uint32_t data); // AUD_NSIZE (write)
	uint32_t reg_2018_r();          // AUD_NCONFIG (read)
	void reg_2018_w(uint32_t data); // AUD_NCONFIG (write)
	uint32_t reg_201c_r();          // AUD_DMACNTL (read)
	void reg_201c_w(uint32_t data); // AUD_DMACNTL (write)

	/* vidUnit registers */

	uint32_t reg_3000_r();          // VID_CSTART (read-only)
	uint32_t reg_3004_r();          // VID_CSIZE (read-only)
	uint32_t reg_3008_r();          // VID_CCNT (read-only)
	uint32_t reg_300c_r();          // VID_NSTART (read)
	void reg_300c_w(uint32_t data); // VID_NSTART (write)
	uint32_t reg_3010_r();          // VID_NSIZE (read)
	void reg_3010_w(uint32_t data); // VID_NSIZE (write)
	uint32_t reg_3014_r();          // VID_DMACNTL (read)
	void reg_3014_w(uint32_t data); // VID_DMACNTL (write)
	uint32_t reg_3018_r();          // VID_FCNTL (read)
	void reg_3018_w(uint32_t data); // VID_FCNTL (write)
	uint32_t reg_301c_r();          // VID_BLNKCOL (read)
	void reg_301c_w(uint32_t data); // VID_BLNKCOL (write)
	uint32_t reg_3020_r();          // VID_HSTART (read)
	void reg_3020_w(uint32_t data); // VID_HSTART (write)
	uint32_t reg_3024_r();          // VID_HSIZE (read)
	void reg_3024_w(uint32_t data); // VID_HSIZE (write)
	uint32_t reg_3028_r();          // VID_VSTART (read)
	void reg_3028_w(uint32_t data); // VID_VSTART (write)
	uint32_t reg_302c_r();          // VID_VSIZE (read)
	void reg_302c_w(uint32_t data); // VID_VSIZE (write)
	uint32_t reg_3030_r();          // VID_HINTLINE (read)
	void reg_3030_w(uint32_t data); // VID_HINTLINE (write)
	uint32_t reg_3034_r();          // VID_CLINE (read-only)
	uint32_t reg_3038_r();          // VID_INTSTAT (read)
	void reg_3138_w(uint32_t data); // VID_INTSTAT (clear)
	uint32_t reg_303c_r();          // VID_INTEN_S (read)
	void reg_303c_w(uint32_t data); // VID_INTEN_S (write)
	void reg_313c_w(uint32_t data); // VID_INTEN_C (clear)

	/* devUnit registers */

	uint32_t reg_4000_r();          // DEV_IRDATA (read-only)
	uint32_t reg_4004_r();          // DEV_LED (read)
	void reg_4004_w(uint32_t data); // DEV_LED (write)
	uint32_t reg_4008_r();          // DEV_IDCNTL (read)
	void reg_4008_w(uint32_t data); // DEV_IDCNTL (write)
	uint32_t reg_400c_r();          // DEV_NVCNTL (read)
	void reg_400c_w(uint32_t data); // DEV_NVCNTL (write)
	uint32_t reg_4010_r();          // DEV_SCCNTL (read)
	void reg_4010_w(uint32_t data); // DEV_SCCNTL (write)
	uint32_t reg_4014_r();          // DEV_EXTTIME (read)
	void reg_4014_w(uint32_t data); // DEV_EXTTIME (write)
	uint32_t reg_4018_r();          // DEV_ (read)
	void reg_4018_w(uint32_t data); // DEV_ (write)

	// The boot ROM seems to write to register 4018, which is not mentioned anywhere in the documentation.

	uint32_t reg_4020_r();          // DEV_KBD0 (read)
	void reg_4020_w(uint32_t data); // DEV_KBD0 (write)
	uint32_t reg_4024_r();          // DEV_KBD1 (read)
	void reg_4024_w(uint32_t data); // DEV_KBD1 (write)
	uint32_t reg_4028_r();          // DEV_KBD2 (read)
	void reg_4028_w(uint32_t data); // DEV_KBD2 (write)
	uint32_t reg_402c_r();          // DEV_KBD3 (read)
	void reg_402c_w(uint32_t data); // DEV_KBD3 (write)
	uint32_t reg_4030_r();          // DEV_KBD4 (read)
	void reg_4030_w(uint32_t data); // DEV_KBD4 (write)
	uint32_t reg_4034_r();          // DEV_KBD5 (read)
	void reg_4034_w(uint32_t data); // DEV_KBD5 (write)
	uint32_t reg_4038_r();          // DEV_KBD6 (read)
	void reg_4038_w(uint32_t data); // DEV_KBD6 (write)
	uint32_t reg_403c_r();          // DEV_KBD7 (read)
	void reg_403c_w(uint32_t data); // DEV_KBD7 (write)

	uint32_t reg_4040_r();          // DEV_MOD0 (read)
	void reg_4040_w(uint32_t data); // DEV_MOD0 (write)
	uint32_t reg_4044_r();          // DEV_MOD1 (read)
	void reg_4044_w(uint32_t data); // DEV_MOD1 (write)
	uint32_t reg_4048_r();          // DEV_MOD2 (read)
	void reg_4048_w(uint32_t data); // DEV_MOD2 (write)
	uint32_t reg_404c_r();          // DEV_MOD3 (read)
	void reg_404c_w(uint32_t data); // DEV_MOD3 (write)
	uint32_t reg_4050_r();          // DEV_MOD4 (read)
	void reg_4050_w(uint32_t data); // DEV_MOD4 (write)
	uint32_t reg_4054_r();          // DEV_MOD5 (read)
	void reg_4054_w(uint32_t data); // DEV_MOD5 (write)
	uint32_t reg_4058_r();          // DEV_MOD6 (read)
	void reg_4058_w(uint32_t data); // DEV_MOD6 (write)
	uint32_t reg_405c_r();          // DEV_MOD7 (read)
	void reg_405c_w(uint32_t data); // DEV_MOD7 (write)

	/* memUnit registers */

	uint32_t reg_5000_r();          // MEM_CNTL (read)
	void reg_5000_w(uint32_t data); // MEM_CNTL (write)
	uint32_t reg_5004_r();          // MEM_REFCNT (read)
	void reg_5004_w(uint32_t data); // MEM_REFCNT (write)
	uint32_t reg_5008_r();          // MEM_DATA (read)
	void reg_5008_w(uint32_t data); // MEM_DATA (write)
	uint32_t reg_500c_r();          // MEM_CMD (read)
	void reg_500c_w(uint32_t data); // MEM_CMD (write-only)
	uint32_t reg_5010_r();          // MEM_TIMING (read)
	void reg_5010_w(uint32_t data); // MEM_TIMING (write)

};

DECLARE_DEVICE_TYPE(SPOT_ASIC, spot_asic_device)

#endif // MAME_WEBTV_SPOT_ASIC_H