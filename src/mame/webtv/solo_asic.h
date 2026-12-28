// license: BSD-3-Clause
// copyright-holders: FairPlay137, wtvemac

// Description here

#ifndef MAME_WEBTV_SOLO_ASIC_H
#define MAME_WEBTV_SOLO_ASIC_H

#pragma once

#include "diserial.h"
#include "bus/rs232/rs232.h"
#include "cpu/mips/mips3.h"
#include "solo_asic_video.h"
#include "solo_asic_audio.h"
#include "utv_sc.h"
#include "utv_ca_card.h"
#include "wtvir.h"
#include "wtvdbg.h"
#include "wtvsc.h"
#include "wtvsoftmodem.h"
#include "machine/ds2401.h"
#include "machine/i2cmem.h"
#include "machine/ins8250.h"
#include "bus/ata/ataintf.h"
#include "ecp_lpt.h"
#include "machine/watchdog.h"

//
// The CHIPID value is accessed via the 0x04000000 SOLO register.
// The value is stored internally in the SOLO.
//
// ASIC type ID
constexpr uint32_t CHIPID_ASIC_SHIFT      = 24;
constexpr uint32_t CHIPID_ASIC_MASK       = 0xff << CHIPID_ASIC_SHIFT;
constexpr uint32_t CHIPID_ASIC_SPOT       = 0x00 << CHIPID_ASIC_SHIFT;
constexpr uint32_t CHIPID_ASIC_FIDO1      = 0x01 << CHIPID_ASIC_SHIFT;
constexpr uint32_t CHIPID_ASIC_FIDO2      = 0x02 << CHIPID_ASIC_SHIFT;
constexpr uint32_t CHIPID_ASIC_SOLO1      = 0x03 << CHIPID_ASIC_SHIFT; // All SOLO boxes before the UltimateTV
constexpr uint32_t CHIPID_ASIC_SOLO2      = 0x04 << CHIPID_ASIC_SHIFT; // UltimateTV/LC3 SOLO2 (added dmaUnit, S/PDIF support probably other undocumented features)
constexpr uint32_t CHIPID_ASIC_DINKY      = 0x05 << CHIPID_ASIC_SHIFT; // New classic/BPS SOLO chip
constexpr uint32_t CHIPID_ASIC_UTVDEV     = 0x09 << CHIPID_ASIC_SHIFT; // SOLO+FUD in UltimateTV 2002 Prototype Box. Labeled "eSilicon EC182535-HGB-E"
// ASIC revision
constexpr uint32_t CHIPID_REV_SHIFT       = 20;
constexpr uint32_t CHIPID_REV_MASK        = 0x0fU << CHIPID_REV_SHIFT;
// ASIC fab company
constexpr uint32_t CHIPID_FAB_SHIFT       = 16;
constexpr uint32_t CHIPID_FAB_MASK        = 0x0f << CHIPID_FAB_SHIFT;
constexpr uint32_t CHIPID_FAB_CHIPEXPRESS = 0x00 << CHIPID_FAB_SHIFT;
constexpr uint32_t CHIPID_FAB_NEC         = 0x01 << CHIPID_FAB_SHIFT;
constexpr uint32_t CHIPID_FAB_TOSHIBA     = 0x02 << CHIPID_FAB_SHIFT;
constexpr uint32_t CHIPID_FAB_ESILICON    = 0x04 << CHIPID_FAB_SHIFT;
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
// The SYSCONFIG value is accessed via the 0x04001000 SOLO register.
// The value is set/latched via strapping resistors on the board connected to the RIO bus address and CE pins (20 SOLO pins on the LC2, 25 SOLO2 pins on the UTV)
// These are default RIO and CE address pin levels and are probably read early in the SOLO bringup. The SOLO otherwise drives the value of the address and CE pins to command devices on the RIO bus.
// The SYSCONFIG RIO address and CE pins are renamed "CONFIG_BITS" in the schematic. Pulling a pin high (3.3v) will set the bit to 1, pulling it low (gnd) will set the bit to 0.
//
// Schematic/board references:
//     LC2 = LC2_Schematic.pdf page 34 (schematic page 34 of 34) and LC2-W_Schematic.pdf page 33 (schematic page 34 of 34)
//           This uses RIO address pins only. Address pin 2 = SYSCONFIG bit 2 ... address pin 22 = SYSCONFIG bit 22. Bits 2 and 3 can be jumper selected. SYSCONFIG bits 0 and 1 are always 0.
//           You can find the resistors near the IR receiver, the jumpers are between the IDE data and power connector
//     UTV = UltimateTV from SAT-W60.pdf page 40 (schematic page 26 of 37)
//           This uses RIO address and CE pins. Address pin 0 = SYSCONFIG bit 0 ... address pin 21 = SYSCONFIG bit 21. CE pin 0 = SYSCONFIG bit 22 ... CE pin 3 = SYSCONFIG bit 25
//           You can find the resistors in several places on the board. Mostly clustered around the IDE connector/bootrom chip.
//
// Below are bit values based on the initial address and CE pin levels set on the board.
//
constexpr uint32_t SYSCONFIG_UNKNOWN25       = 1 << 25; // UTV R1225 (hi) unknown what this is, probably unused or reserved
constexpr uint32_t SYSCONFIG_UNKNOWN24       = 1 << 24; // UTV R1224 (hi) unknown what this is, probably unused or reserved
constexpr uint32_t SYSCONFIG_CPUHALFMULT     = 1 << 23; // UTV R1223 (lo) for the UTV/SOLO2: 0=2x/3x CPU clock multiplier, 1=2.5x/3.5x CPU clock multiplier
constexpr uint32_t SYSCONFIG_SMARTCARD1      = 1 << 22; // LC2 R1222 (lo), UTV R1222 (hi) 0=sucUnit slot 1 (sucsc0) is serial/uart, 1=sucUnit slot 1 (sucsc0) is a smart card
constexpr uint32_t SYSCONFIG_SMARTCARD0      = 1 << 21; // LC2 R1221 (hi), UTV R1221 (lo) 0=sucUnit slot 0 (sucgpu) is serial/uart [this is the CA smart card on the UTV], 1=sucUnit slot 0 (sucgpu) is a smart card
constexpr uint32_t SYSCONFIG_CPU4640         = 1 << 20; // LC2 R1220 (hi), UTV R1220 (lo) 0=R5230, 1=R4640
constexpr uint32_t SYSCONFIG_BIG_ENDIAN      = 1 << 19; // LC2 R1219 (hi), UTV R1219 (hi) 0=start with little endian, 1=start with big endian. On the UTV it software-selects little endian after boot.
constexpr uint32_t SYSCONFIG_MEMCAS2         = 1 << 18; // LC2 R1218 (hi), UTV R1218 (hi) SDRAM speed: 0=CAS latency 3, 1=CAS latency 2
constexpr uint32_t SYSCONFIG_CPUMULT2X       = 1 << 17; // LC2 R1217 (hi), UTV R1217 (lo) 0=3x CPU clock multiplier, 1=2x CPU clock multiplier
// CPU output driver slew rate. Unused on the LC2 SOLO, seems to be used on the UTV/SOLO2
constexpr uint32_t SYSCONFIG_CPUDRIVE_SHIFT  = 15;
constexpr uint32_t SYSCONFIG_CPUDRIVE_MASK   = 0x03 << SYSCONFIG_CPUDRIVE_SHIFT;
constexpr uint32_t SYSCONFIG_CPUDRIVE_67     = 0x00 << SYSCONFIG_CPUDRIVE_SHIFT;
constexpr uint32_t SYSCONFIG_CPUDRIVE_50     = 0x01 << SYSCONFIG_CPUDRIVE_SHIFT;
constexpr uint32_t SYSCONFIG_CPUDRIVE_100    = 0x02 << SYSCONFIG_CPUDRIVE_SHIFT;
constexpr uint32_t SYSCONFIG_CPUDRIVE_83     = 0x03 << SYSCONFIG_CPUDRIVE_SHIFT;
// Board type. LC2 R1214+R1213+R1212 (lo+lo+lo), UTV R1214+R1213+R1212 (hi+hi+lo)
constexpr uint32_t SYSCONFIG_BRDTYPE_SHIFT   = 12;
constexpr uint32_t SYSCONFIG_BRDTYPE_MASK    = 0x07 << SYSCONFIG_BRDTYPE_SHIFT;
constexpr uint32_t SYSCONFIG_BRDTYPE_LC3DEV  = 0x01 << SYSCONFIG_BRDTYPE_SHIFT; // "Frank"
constexpr uint32_t SYSCONFIG_BRDTYPE_LC2J    = 0x02 << SYSCONFIG_BRDTYPE_SHIFT; // Also called 5230J
constexpr uint32_t SYSCONFIG_BRDTYPE_LC3DEV2 = 0x03 << SYSCONFIG_BRDTYPE_SHIFT; // "Frank2"
constexpr uint32_t SYSCONFIG_BRDTYPE_WEBSTAR = 0x04 << SYSCONFIG_BRDTYPE_SHIFT;
constexpr uint32_t SYSCONFIG_BRDTYPE_BPS     = 0x05 << SYSCONFIG_BRDTYPE_SHIFT;
constexpr uint32_t SYSCONFIG_BRDTYPE_LC3DTV  = 0x06 << SYSCONFIG_BRDTYPE_SHIFT; // Retail UltimateTV also called LC3-SAT, Mercury, DSS and "Elmer". No idea why so many names, probably a lot of hands in the pot by the point this was being dreamed up.
constexpr uint32_t SYSCONFIG_BRDTYPE_OTHER   = 0x07 << SYSCONFIG_BRDTYPE_SHIFT; // "Thompson - eTV" when the SYSCONFIG_BRDREV is 0. The firmware sets board type = 9 when the CHIPID is CHIPID_ASIC_UTVDEV
// Board revision. LC2 R1211+R1210+R1209+R1208 (lo+hi+hi+hi), UTV R1211+R1210+R1209+R1208 (lo+hi+hi+lo)
constexpr uint32_t SYSCONFIG_BRDREV_SHIFT    = 8;
constexpr uint32_t SYSCONFIG_BRDREV_MASK     = 0x0f << SYSCONFIG_BRDREV_SHIFT;
//
constexpr uint32_t SYSCONFIG_UNKNOWN7        = 1 << 7; // LC2 R1207 (lo), UTV R1207 (lo) unknown what this is, probably unused or reserved
constexpr uint32_t SYSCONFIG_UNKNOWN6        = 1 << 6; // LC2 R1206 (lo), UTV R1206 (lo) unknown what this is, probably unused or reserved
constexpr uint32_t SYSCONFIG_VIDNOINVERT     = 1 << 5; // LC2 R1205 (lo), UTV R1205 (hi). for the UTV/SOLO2: 0=video DAC output is inverted, 1=normal. Ignored by the firmware on board types 0-5
constexpr uint32_t SYSCONFIG_CPUENHANCED     = 1 << 4; // LC2 R1204 (lo), UTV R1204 (hi). for the UTV/SOLO2: 1=enhanced CPU interface, used with external bridge chips (CPU bus master)
constexpr uint32_t SYSCONFIG_PAL             = 1 << 3; // LC2 R1203 (lo) [this is also R1224+J1202], UTV R1203 (lo). 0=use NTSC mode, 1=use PAL mode
constexpr uint32_t SYSCONFIG_FLASH           = 1 << 2; // LC2 R1202 (lo) [this is also R1223+J1201], UTV R1202 (lo). 0=hard disk, 1=flash (no hard disk)
constexpr uint32_t SYSCONFIG_UNKNOWN1        = 1 << 1; // UTV R1201 (hi) unknown what this is, probably unused or reserved
constexpr uint32_t SYSCONFIG_ROM16           = 1 << 0; // UTV R1200 (hi) for the UTV/SOLO2: 0=ROM use 8-bit data mode, 1=ROM use 16-bit data mode
//
constexpr uint32_t SYSCONFIG_LC2_CPU4640_BASE = // 0x003f8000 + a SOLO1 or DINKY
	  SYSCONFIG_SMARTCARD0
	| SYSCONFIG_CPU4640
	| SYSCONFIG_BIG_ENDIAN
	| SYSCONFIG_MEMCAS2
	| SYSCONFIG_CPUMULT2X
	| SYSCONFIG_CPUDRIVE_83;
constexpr uint32_t SYSCONFIG_LC2_CPU5230_BASE = // 0x002f8000 + a SOLO1 or DINKY
	 SYSCONFIG_SMARTCARD0
	| SYSCONFIG_BIG_ENDIAN
	| SYSCONFIG_MEMCAS2
	| SYSCONFIG_CPUMULT2X
	| SYSCONFIG_CPUDRIVE_83;
constexpr uint32_t SYSCONFIG_LC3_CPU5231_BASE = // 0x030d8033 + a SOLO2 or UTVDEV
	  SYSCONFIG_UNKNOWN25
	| SYSCONFIG_UNKNOWN24
	| SYSCONFIG_BIG_ENDIAN
	| SYSCONFIG_MEMCAS2
	| SYSCONFIG_CPUDRIVE_83
	| SYSCONFIG_VIDNOINVERT
	| SYSCONFIG_CPUENHANCED
	| SYSCONFIG_UNKNOWN1
	| SYSCONFIG_ROM16;
// The CPU clock is the bus clock multiplied by 2x or 3x for SOLO1, and 2x, 2.5x, 3x or 3.5x on SOLO2.
constexpr XTAL sysconfig_busspeed(XTAL cpu_speed, uint32_t sys_config)
{
	// Counted in halves so SOLO2's 2.5x and 3.5x stay whole numbers (2x=4 halves, 2.5x=5 halves, 3x=6 halves, 3.5x=7 halves)
	const uint32_t half_mults = ((sys_config & SYSCONFIG_CPUMULT2X) ? 4 : 6) + ((sys_config & SYSCONFIG_CPUHALFMULT) ? 1 : 0);

	return (cpu_speed * 2) / half_mults;
}

constexpr uint32_t CHPCNTL_WDENAB_MASK     = 0x03 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ0     = 0x00 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ1     = 0x01 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ2     = 0x02 << 30;
constexpr uint32_t CHPCNTL_WDENAB_SEQ3     = 0x03 << 30;
constexpr uint32_t CHPCNTL_AUDCLKDIV_SHIFT = 26;
constexpr uint32_t CHPCNTL_AUDCLKDIV_MASK  = 0x0f << CHPCNTL_AUDCLKDIV_SHIFT;

constexpr uint32_t ERR_LOWWRITE = 1 << 7; // low memory write fence error
constexpr uint32_t ERR_F1READ   = 1 << 6; // BUS_FENADDR1 read fence check error
constexpr uint32_t ERR_F1WRITE  = 1 << 5; // BUS_FENADDR1 write fence check error
constexpr uint32_t ERR_F2READ   = 1 << 4; // BUS_FENADDR2 read fence check error
constexpr uint32_t ERR_F2WRITE  = 1 << 3; // BUS_FENADDR2 write fence check error
constexpr uint32_t ERR_TIMEOUT  = 1 << 2; // io timeout error
constexpr uint32_t ERR_OW       = 1 << 0; // double-fault

constexpr uint32_t RESETCAUSE_SOFTWARE = 1 << 2;
constexpr uint32_t RESETCAUSE_WATCHDOG = 1 << 1;
constexpr uint32_t RESETCAUSE_SWITCH   = 1 << 0;

constexpr uint32_t BOOTMODE_BIG_ENDIAN = 1 << 8;

constexpr uint32_t WATCHDOG_TIMER_USEC = 1000000;
constexpr uint16_t TCOMPARE_TIMER_USEC = 50000;

constexpr uint32_t BUS_INT_VIDEO = 1 << 7; // vidUnit, gfxUnit, divUnit, or potUnit interrupt
constexpr uint32_t BUS_INT_AUDIO = 1 << 6; // Soft mode, divUnit and audio in/out interrupt
constexpr uint32_t BUS_INT_RIO   = 1 << 5; // modem IRQ
constexpr uint32_t BUS_INT_DEV   = 1 << 4; // IR data ready to read
constexpr uint32_t BUS_INT_TIMER = 1 << 3; // Timer interrupt (TCOUNT == TCOMPARE)
constexpr uint32_t BUS_INT_FENCE = 1 << 2; // Fence error

constexpr uint32_t BUS_INT_DEV_UNKNOWN   = 1 << 9; // Unknown but UltimateTV builds check this.
constexpr uint32_t BUS_INT_DEV_DMA       = 1 << 8; // Seems to be used for disk IO on the UltimateTV
constexpr uint32_t BUS_INT_DEV_GPIO      = 1 << 7;
constexpr uint32_t BUS_INT_DEV_UART      = 1 << 6;
constexpr uint32_t BUS_INT_DEV_SMARTCARD = 1 << 5;
constexpr uint32_t BUS_INT_DEV_PARPORT   = 1 << 4;
constexpr uint32_t BUS_INT_DEV_IROUT     = 1 << 3;
constexpr uint32_t BUS_INT_DEV_IRIN      = 1 << 2;

constexpr uint32_t BUS_INT_RIO_DEVICE3 = 1 << 5;
constexpr uint32_t BUS_INT_RIO_DEVICE2 = 1 << 4;
constexpr uint32_t BUS_INT_RIO_DEVICE1 = 1 << 3;
constexpr uint32_t BUS_INT_RIO_DEVICE0 = 1 << 2;

constexpr uint32_t BUS_INT_TIM_SYSTIMER = 1 << 3;
constexpr uint32_t BUS_INT_TIM_BUSTOUT  = 1 << 2;

constexpr uint32_t UTV_DMAMODE_READ    = 1 << 0;
constexpr uint32_t UTV_DMACNTL_READY   = 1 << 2;

constexpr uint32_t NVCNTL_SCL      = 1 << 3;
constexpr uint32_t NVCNTL_WRITE_EN = 1 << 2;
constexpr uint32_t NVCNTL_SDA_W    = 1 << 1;
constexpr uint32_t NVCNTL_SDA_R    = 1 << 0;

// Softmodem GPIO bits (but also used on hardmodem chips)
//
// On the UTV there's an AltoCom binary blob (/System/GCC_SM.mod) that calls into modem.dll to set these bits below.
// On WebTV OS boxes it mostly uses GPIO_SOFTMODEM_RESET (MOD_RESET_N in the schematic) which is the same as DAA_HOOKSW_N. Some WebTV OS builds use an external softmodem blob like the UTV, some staticly link it.
//
// This is pin unconnected  on the Rockwell RCVDL56ACFW hardmodem on LC2 boxes but a path was traced out in the LC2 schematic.
// This is pin 23 of the DM207 named "DAA_LSTAT" in SAT-W60.pdf (and the LC2 schematic)
// DM207 datasheet notes (out): Line Status-In idle mode, this pin outputs a series of pulses whose frequency is directly related to line voltage (V/f function). In snoop or Off-hook modes, the output will give a single pulse if the line current is suddenly decreased indicating a parallel phone going Off-hook.
constexpr uint32_t GPIO_SOFTMODEM_LSTAT      = 1 << 4;
// This bit is 0 (low) when the hook relay activates on the UTV. Used to reset the 
// This is pin 21 of the DM207 named "DAA_HOOKSW_N" in SAT-W60.pdf (and the LC2 schematic)
// DM207 datasheet notes (in): OFF-HOOK LOW-Negative assertion Off-hook control input. Includes an internal pull-up resistor
constexpr uint32_t GPIO_SOFTMODEM_HOOKSW     = 1 << 14;
// This is just to make the name more clear with how software uses this HOOKSW pin. Same explanation as GPIO_SOFTMODEM_HOOKSW
constexpr uint32_t GPIO_SOFTMODEM_RESET      = 1 << 14;
// This is pin 6 of the DM207 named "DAA_SNOOP_N" in SAT-W60.pdf (and the LC2 schematic)
// DM207 datasheet notes (in): On-hook Monitor Low-Logic Low activates the On-hook Monitor function, which includes an internal pull-up resistor.
constexpr uint32_t GPIO_SOFTMODEM_SNOOP      = 1 <<  5;
// This appeard to be connected to pin 15 of the Si2456 on the hardmodem UTV dev box. No schematic available to me.
// This is pin 53 on the Rockwell RCVDL56ACFW hardmodem on LC2 boxes.
// This is pin 22 of the DM207 named "DAA_SRING_DET" in SAT-W60.pdf (and the LC2 schematic)
// On softmodem boxes, this bit alternates between 0 and 1 and is checked while the line is off hook.
// DM207 datasheet notes (out): RING Detect-In IDLE modes it outputs a 4 ms positive pulse for each full cycle or half cycle depending on the value of pin #7 on the DL207. In snoop or Off-hook modes, the output is the same as LSTAT.
constexpr uint32_t GPIO_SOFTMODEM_RING_DET   = 1 <<  6;
// The UTV gives up if GPIO_SOFTMODEM_RING_DET doesn't alternate within 1 second (via modem.dll dissasembly)
////XXXX This checker is also used on the hardmodem UTV dev box (Silicon Laboratories Si2456)
// I'm just satisfying software with a change rate that's less than 1s but not so low it causes performance issues with MAME.
// This probably fires based on the polarity of the line waveform, which would change much faster than this.
constexpr uint32_t UTV_RING_DET_CHECKER_USEC = 250000; // 250ms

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

constexpr uint8_t MODFW_NULL_RESULT             = 0x00000000;
constexpr uint8_t MODFW_RBR_ACK                 = 0x2e;
constexpr uint8_t MODFW_LSR_READY               = 0x21;
constexpr uint8_t MODFW_MSG_IDX_FLUSH0          = 0x2;
constexpr uint8_t MODFW_MSG_IDX_FLUSH1          = 0x1d;

constexpr uint8_t modfw_message[] = "\x0a\x0a.""Download Modem Firmware ................""\x0d\x0a""Modem Firmware Successfully Loaded""\x0d\x0a";
constexpr uint8_t modfw_enable_string[] = "AT**\x0d";
constexpr uint8_t modfw_reset_string[] = "ATZ\x0d";

constexpr uint32_t SUC_UART_IRQ_RX_TRIGGER  = 1 << 2; 
constexpr uint32_t SUC_UART_IRQ_TX_EMPTY    = 1 << 5;
constexpr uint32_t SUC_HARDMODEM_FIFO_DEPTH = 16;

class solo_asic_device : public device_t, public device_serial_interface
{

public:

	solo_asic_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0, uint32_t chip_id = 0, uint32_t sys_config = 0, uint32_t aud_clock = 44100, bool softmodem_enabled = false, bool is_utv = false);

	void map(address_map &map);
	void bus_unit_map(address_map &map);
	void rom_unit_map(address_map &map);
	void dev_unit_map(address_map &map);
	void mem_unit_map(address_map &map);
	void suc_unit_map(address_map &map);
	void mod_unit_map(address_map &map);
	void dma_unit_map(address_map &map);

	void hardware_modem_map(address_map &map);
	void ide_map(address_map &map);

	template <typename T> void set_serial_id(T &&tag) { m_serial_id.set_tag(std::forward<T>(tag)); }
	template <typename T> void set_ata(T &&tag) { m_ata.set_tag(std::forward<T>(tag)); }

	using sopts_func_t = std::function<void(device_slot_interface&)>;
	void connect_pport_centronics(machine_config &config, const char *tag, sopts_func_t slot_options_func, const char *default_option);

	auto reset_hack_callback() { return m_reset_hack_cb.bind(); }
	auto sda_r_callback() { return m_iic_sda_in_cb.bind(); }
	auto sda_w_callback() { return m_iic_sda_out_cb.bind(); }

	void irq_ide1_w(int state);
	void irq_ide2_w(int state);
	void nand_rb_w(int state);
	int ca_card_present() { return m_is_utv && !m_main_sc->mounted() && m_sc0.m_present; }
	void dmarq_ide1_w(int state);

	// A WebTV Port access got no answer (empty slot)
	void wtvport_timeout(offs_t address, bool write);

	uint8_t sda_r();
	void sda_w(uint8_t state);
	uint8_t scl_r();
	void scl_w(uint8_t state);

protected:

	virtual void device_add_mconfig(machine_config &config) override;
	virtual void device_start() override;
	virtual void device_reset() override;
	virtual void device_stop() override;

	uint32_t m_chip_id = 0x03120000;
	uint32_t m_sys_config = 0x00000000;
	
	uint32_t m_chpcntl;

	uint8_t m_wdenable;
	uint8_t m_wdvalue;

	uint32_t m_fence1_addr;
	uint32_t m_fence1_mask;
	uint32_t m_fence2_addr;
	uint32_t m_fence2_mask;
	uint32_t m_tcompare;
	uint32_t m_resetcause;
	uint32_t m_j1fenladdr;
	uint32_t m_j1fenhaddr;
	uint32_t m_j2fenladdr;
	uint32_t m_j2fenhaddr;
	uint32_t m_bootmode;
	uint32_t m_use_bootmode;

	uint32_t m_bus_intenable;
	uint32_t m_bus_intstat;
	uint32_t m_busgpio_intenable;
	uint32_t m_busgpio_intstat;
	uint32_t m_busgpio_intpol;
	uint32_t m_busaud_intenable;
	uint32_t m_busaud_intstat;
	uint32_t m_busdev_intenable;
	uint32_t m_busdev_intstat;
	uint32_t m_busrio_intenable;
	uint32_t m_busrio_intstat;
	bool m_nand_busy;
	uint32_t m_bustim_intenable;
	uint32_t m_bustim_intstat;

	uint8_t m_errenable;
	uint8_t m_errstat;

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

	uint32_t m_rom_cntl0;
	uint32_t m_rom_cntl1;
	uint32_t m_dev_cntl0;
	uint32_t m_dev_cntl1;
	uint32_t m_wtvport_cntl;
	uint32_t m_rio_cntl;

	uint32_t m_erraddr;

	uint32_t m_aud_clock;

	uint32_t m_dev_idcntl;
	uint8_t m_dev_id_state;
	uint8_t m_dev_id_bit;
	uint8_t m_dev_id_bitidx;
	uint32_t m_dev_gpio_in;
	uint32_t m_dev_gpio_out;
	uint32_t m_dev_gpio_in_mask;
	uint32_t m_dev_gpio_out_mask;

	uint16_t m_smrtcrd_serial_bitmask = 0x0;
	uint16_t m_smrtcrd_serial_rxdata = 0x0;

	// The names for these are guesses from reading the dissasembly.
	uint32_t m_utvdma_src;       // Solo register 0x0400c020
	uint32_t m_utvdma_dst;       // Solo register 0x0400c024
	uint32_t m_utvdma_size;      // Solo register 0x0400c028
	uint32_t m_utvdma_mode;      // Solo register 0x0400c02c
	uint32_t m_utvdma_cntl;      // Solo register 0x0400c040
	uint32_t m_utvdma_locked;    // Solo register 0x0400c100
	uint32_t m_utvdma_csrc;
	uint32_t m_utvdma_cdst;
	uint32_t m_utvdma_csize;
	uint32_t m_utvdma_cmode;
	uint32_t m_utvdma_started;
	uint32_t m_utvdma_ccnt;
	uint32_t m_ide1_dmarq_state;

	bool m_softmodem_enabled;
	bool m_hardmodem_enabled;
	bool m_has_rio_hardmodem;
	bool m_has_sucserial_hardmodem;
	bool m_is_utv;
	uint8_t modem_txbuff[MBUFF_MAX_SIZE];
	uint32_t modem_txbuff_size;
	uint32_t modem_txbuff_index;
	bool modem_should_threint;
	bool modfw_mode;
	uint32_t modfw_message_index;
	bool modfw_will_flush;
	bool modfw_will_ack;
	uint32_t modfw_enable_index;
	uint32_t modfw_reset_index;
	bool do7e_hack = false;
	uint32_t m_sucgpu_ier = 0;

private:

	required_device<mips3_device> m_hostcpu;
	required_shared_ptr<uint32_t> m_hostram;
	required_device<solo_asic_video_device> m_video;
	required_device<solo_asic_audio_device> m_audio;
	required_device<ds2401_device> m_serial_id;
	required_device<wtvir_sejin_device> m_irkbdc;
	optional_device<ns16550_device> m_modem_uart;
	optional_device<wtvsoftmodem_device> m_softmodem_uart;
	optional_device<wtvdbg_rs232_device> m_debug_uart; // SUCSC0/SUCGPU: debug uart on either suc serial slot depending on the board.
	optional_device<wtvdbg_rs232_device> m_suc_modem_uart; // SUCSC0: hardmodem device on a UltimateTV dev board
	required_device<wtvsc_device> m_main_sc; // SUCSC0: the WebTV Smart Card on non-UTV boxes, the CA card on the UTV
	optional_device<wtvsc_device> m_utv_sc; // SUCGPU in WebTV Smart Card on UTV boxes
	required_device<ecp_lpt_device> m_pport;
	required_device<watchdog_timer_device> m_watchdog;

	output_finder<> m_power_led;
	output_finder<> m_connect_led;
	output_finder<> m_message_led;

	optional_device<ata_interface_device> m_ata;

	devcb_write_line m_reset_hack_cb;
	devcb_read8 m_iic_sda_in_cb;
	devcb_write8 m_iic_sda_out_cb;

	utv_sc m_sc0;
	utv_sc m_gpu_sc;
	bool m_gpu_sc_mode = false; // SUCGPU is a Smart Card interface instead of the debug serial port (UTV only)

	emu_timer *modem_buffer_timer = nullptr;
	TIMER_CALLBACK_MEMBER(flush_modem_buffer);

	emu_timer *compare_timer = nullptr;
	TIMER_CALLBACK_MEMBER(timer_irq);

	emu_timer *utv_line_voltage_timer = nullptr;
	TIMER_CALLBACK_MEMBER(utv_line_voltage_checker);

	emu_timer *m_sc_timer = nullptr;
	TIMER_CALLBACK_MEMBER(sc_tick);

	void main_sc_mounted(int state);
	void utv_sc_mounted(int state);
	void update_sc0_card();
	void update_gpu_card();
	void update_sc_timer();
	void update_sucunit_irqs();
	uint32_t sucserial_hardmodem_isr();

	void int_enable_vid_w(int state);
	void irq_vid_w(int state);
	void int_enable_aud_w(int state);
	void irq_aud_w(int state);
	void irq_modem_w(int state);
	void irq_uart_w(int state);
	void irq_smc_w(int state);
	void irq_pport_w(int state);
	void dmarq_dmaread(uint32_t* dmarq_state, uint32_t ide_device_base, uint32_t buf_start, uint32_t buf_size);
	void dmarq_dmawrite(uint32_t* dmarq_state, uint32_t ide_device_base, uint32_t buf_start, uint32_t buf_size);
	void irq_keyboard_w(int state);
	void set_gpio_irq(uint32_t mask, int state);
	void set_dev_irq(uint32_t mask, int state);
	void set_rio_irq(uint32_t mask, int state);
	void set_timer_irq(uint32_t mask, int state);
	void set_bus_irq(uint32_t mask, int state);

	void validate_active_area();
	void watchdog_enable(int state);
	bool is_webtvos();
	void modfw_hack_begin();
	void modfw_hack_end();
	void mod_reset();

	/* busUnit registers */

	uint32_t reg_0000_r();          // BUS_CHIPID (read-only)
	uint32_t reg_0004_r();          // BUS_CHPCNTL (read)
	void reg_0004_w(uint32_t data); // BUS_CHPCNTL (write)
	uint32_t reg_0008_r();          // BUS_INTSTAT (read)
	void reg_0008_w(uint32_t data); // BUS_INTSTAT_S (write)
	uint32_t reg_0108_r();          // BUS_INTSTAT (read)
	void reg_0108_w(uint32_t data); // BUS_INTSTAT_C (write)
	uint32_t reg_0050_r();          // BUS_INTSTATRAW (read)
	uint32_t reg_000c_r();          // BUS_INTEN (read)
	void reg_000c_w(uint32_t data); // BUS_INTEN_S (write)
	uint32_t reg_010c_r();          // BUS_INTEN (read)
	void reg_010c_w(uint32_t data); // BUS_INTEN_C (write)
	uint32_t reg_0010_r();          // BUS_ERRSTAT (read)
	void reg_0010_w(uint32_t data); // BUS_ERRSTAT_S (write)
	uint32_t reg_0110_r();          // BUS_ERRSTAT (read)
	void reg_0110_w(uint32_t data); // BUS_ERRSTAT_C (write)
	uint32_t reg_0014_r();          // BUS_ERREN_S (read)
	void reg_0014_w(uint32_t data); // BUS_ERREN_S (write)
	uint32_t reg_0114_r();          // BUS_ERREN_C (read)
	void reg_0114_w(uint32_t data); // BUS_ERREN_C (clear)
	uint32_t reg_0018_r();          // BUS_ERRADDR (read-only)
	uint32_t reg_0030_r();          // BUS_WDVALUE (read)
	void reg_0030_w(uint32_t data); // BUS_WDVALUE (write)
	void reg_0118_w(uint32_t data); // BUS_WDREG_C (clear)
	uint32_t reg_001c_r();          // BUS_FENADDR1 (read)
	void reg_001c_w(uint32_t data); // BUS_FENADDR1 (write)
	uint32_t reg_0020_r();          // BUS_FENMASK1 (read)
	void reg_0020_w(uint32_t data); // BUS_FENMASK1 (write)
	uint32_t reg_0024_r();          // BUS_FENADDR1 (read)
	void reg_0024_w(uint32_t data); // BUS_FENADDR1 (write)
	uint32_t reg_0028_r();          // BUS_FENMASK2 (read)
	void reg_0028_w(uint32_t data); // BUS_FENMASK2 (write)
	uint32_t reg_0048_r();          // BUS_TCOUNT (read)
	void reg_0048_w(uint32_t data); // BUS_TCOUNT (write)
	uint32_t reg_004c_r();          // BUS_TCOMPARE (read)
	void reg_004c_w(uint32_t data); // BUS_TCOMPARE (write)
	uint32_t reg_005c_r();          // BUS_GPINTEN_S (read)
	void reg_005c_w(uint32_t data); // BUS_GPINTEN_S (write)
	uint32_t reg_015c_r();          // BUS_GPINTEN_C (read)
	void reg_015c_w(uint32_t data); // BUS_GPINTEN_C (write)
	uint32_t reg_0058_r();          // BUS_GPINTSTAT (read)
	uint32_t reg_0060_r();          // BUS_GPINTSTAT_S (read)
	void reg_0060_w(uint32_t data); // BUS_GPINTSTAT_S (write)
	uint32_t reg_0158_r();          // BUS_GPINTSTAT_C (read)
	void reg_0158_w(uint32_t data); // BUS_GPINTSTAT_C (write)
	uint32_t reg_0064_r();          // BUS_GPINTPOL (read)
	void reg_0064_w(uint32_t data); // BUS_GPINTPOL (write)
	uint32_t reg_0070_r();          // BUS_AUDINTEN_S (read)
	void reg_0070_w(uint32_t data); // BUS_AUDINTEN_S (write)
	uint32_t reg_0170_r();          // BUS_AUDINTEN_C (read)
	void reg_0170_w(uint32_t data); // BUS_AUDINTEN_C (write)
	uint32_t reg_0068_r();          // BUS_AUDINTSTAT (read)
	uint32_t reg_006c_r();          // BUS_AUDINTSTAT_S (read)
	void reg_006c_w(uint32_t data); // BUS_AUDINTSTAT_S (write)
	uint32_t reg_0168_r();          // BUS_AUDINTSTAT_C (read)
	void reg_0168_w(uint32_t data); // BUS_AUDINTSTAT_C (write)
	uint32_t reg_007c_r();          // BUS_DEVINTEN_S (read)
	void reg_007c_w(uint32_t data); // BUS_DEVINTEN_S (write)
	uint32_t reg_017c_r();          // BUS_DEVINTEN_C (read)
	void reg_017c_w(uint32_t data); // BUS_DEVINTEN_C (write)
	uint32_t reg_0074_r();          // BUS_DEVINTSTAT (read)
	uint32_t reg_0078_r();          // BUS_DEVINTSTAT_S (read)
	void reg_0078_w(uint32_t data); // BUS_DEVINTSTAT_S (write)
	uint32_t reg_0174_r();          // BUS_DEVINTSTAT_C (read)
	void reg_0174_w(uint32_t data); // BUS_DEVINTSTAT_C (write)
	uint32_t reg_0088_r();          // BUS_VIDINTEN_S (read)
	void reg_0088_w(uint32_t data); // BUS_VIDINTEN_S (write)
	uint32_t reg_0188_r();          // BUS_VIDINTEN_C (read)
	void reg_0188_w(uint32_t data); // BUS_VIDINTEN_C (write)
	uint32_t reg_0080_r();          // BUS_VIDINTSTAT (read)
	uint32_t reg_0084_r();          // BUS_VIDINTSTAT_S (read)
	void reg_0084_w(uint32_t data); // BUS_VIDINTSTAT_S (write)
	uint32_t reg_0180_r();          // BUS_VIDINTSTAT_C (read)
	void reg_0180_w(uint32_t data); // BUS_VIDINTSTAT_C (write)
	uint32_t reg_0098_r();          // BUS_RIOINTEN_S (read)
	void reg_0098_w(uint32_t data); // BUS_RIOINTEN_S (write)
	uint32_t reg_0198_r();          // BUS_RIOINTEN_C (read)
	void reg_0198_w(uint32_t data); // BUS_RIOINTEN_C (write)
	uint32_t reg_008c_r();          // BUS_RIOINTSTAT (read)
	uint32_t reg_0090_r();          // BUS_RIOINTSTAT_S (read)
	void reg_0090_w(uint32_t data); // BUS_RIOINTSTAT_S (write)
	uint32_t reg_018c_r();          // BUS_RIOINTSTAT_C (read)
	void reg_018c_w(uint32_t data); // BUS_RIOINTSTAT_C (write)
	uint32_t reg_00a4_r();          // BUS_TIMINTEN_S (read)
	void reg_00a4_w(uint32_t data); // BUS_TIMINTEN_S (write)
	uint32_t reg_01a4_r();          // BUS_TIMINTEN_C (read)
	void reg_01a4_w(uint32_t data); // BUS_TIMINTEN_C (write)
	uint32_t reg_009c_r();          // BUS_TIMINTSTAT (read)
	uint32_t reg_00a0_r();          // BUS_TIMINTSTAT_S (read)
	void reg_00a0_w(uint32_t data); // BUS_TIMINTSTAT_S (write)
	uint32_t reg_019c_r();          // BUS_TIMINTSTAT_C (read)
	void reg_019c_w(uint32_t data); // BUS_TIMINTSTAT_C (write)
	uint32_t reg_00a8_r();          // BUS_RESETCAUSE (read)
	void reg_00a8_w(uint32_t data); // BUS_RESETCAUSE (write)
	void reg_00ac_w(uint32_t data); // BUS_RESETCAUSE_C (write)
	uint32_t reg_00b0_r();          // BUS_J1FENLADDR (read)
	void reg_00b0_w(uint32_t data); // BUS_J1FENLADDR (write)
	uint32_t reg_00b4_r();          // BUS_J1FENHADDR (read)
	void reg_00b4_w(uint32_t data); // BUS_J1FENHADDR (write)
	uint32_t reg_00b8_r();          // BUS_J2FENLADDR (read)
	void reg_00b8_w(uint32_t data); // BUS_J2FENLADDR (write)
	uint32_t reg_00bc_r();          // BUS_J2FENHADDR (read)
	void reg_00bc_w(uint32_t data); // BUS_J2FENHADDR (write)
	uint32_t reg_00c8_r();          // BUS_BOOTMODE (read)
	void reg_00c8_w(uint32_t data); // BUS_BOOTMODE (write)
	uint32_t reg_00cc_r();          // BUS_USEBOOTMODE (read)
	void reg_00cc_w(uint32_t data); // BUS_USEBOOTMODE (write)

	/* romUnit registers */

	uint32_t reg_1000_r();          // ROM_SYSCONF (read-only)
	uint32_t reg_1004_r();          // ROM_CNTL0 (read)
	void reg_1004_w(uint32_t data); // ROM_CNTL0 (write)
	uint32_t reg_1008_r();          // ROM_CNTL1 (read)
	void reg_1008_w(uint32_t data); // ROM_CNTL1 (write)
	uint32_t reg_100c_r();          // DEV_CNTL0 (read)
	void reg_100c_w(uint32_t data); // DEV_CNTL0 (write)
	uint32_t reg_1010_r();          // DEV_CNTL1 (read)
	void reg_1010_w(uint32_t data); // DEV_CNTL1 (write)
	uint32_t reg_101c_r();          // WTV_CNTL (read)
	void reg_101c_w(uint32_t data); // WTV_CNTL (write)
	uint32_t reg_1020_r();          // RIO_CNTL (read)
	void reg_1020_w(uint32_t data); // RIO_CNTL (write)

	/* devUnit registers */

	uint32_t reg_4000_r();          // DEV_IROLD (read-only)
	uint32_t reg_4004_r();          // DEV_LED (read)
	void reg_4004_w(uint32_t data); // DEV_LED (write)
	uint32_t reg_4008_r();          // DEV_IDCNTL (read)
	void reg_4008_w(uint32_t data); // DEV_IDCNTL (write)
	uint32_t reg_400c_r();          // DEV_NVCNTL (read)
	void reg_400c_w(uint32_t data); // DEV_NVCNTL (write)

	uint32_t reg_4010_r();          // DEV_GPIOIN (read)
	void reg_4010_w(uint32_t data); // DEV_GPIOIN (write)
	uint32_t reg_4014_r();          // DEV_GPIOOUT_S (read)
	void reg_4014_w(uint32_t data); // DEV_GPIOOUT_S (write)
	uint32_t reg_4114_r();          // DEV_GPIOOUT_C (read)
	void reg_4114_w(uint32_t data); // DEV_GPIOOUT_C (write)
	uint32_t reg_4018_r();          // DEV_GPIOEN_S (read)
	void reg_4018_w(uint32_t data); // DEV_GPIOEN_S (write)
	uint32_t reg_4118_r();          // DEV_GPIOEN_C (read)
	void reg_4118_w(uint32_t data); // DEV_GPIOEN_C (write)

	uint32_t reg_4020_r();          // DEV_IRIN_SAMPLE (read)
	void reg_4020_w(uint32_t data); // DEV_IRIN_SAMPLE (write)
	uint32_t reg_4024_r();          // DEV_IRIN_REJECT_INT (read)
	void reg_4024_w(uint32_t data); // DEV_IRIN_REJECT_INT (write)
	uint32_t reg_4028_r();          // DEV_IRIN_TRANS_DATA (read)
	uint32_t reg_402c_r();          // DEV_IRIN_STATCNTL (read)
	void reg_402c_w(uint32_t data); // DEV_IRIN_STATCNTL (write)
	// The boot ROM seems to write to register 4018, which is not mentioned anywhere in the documentation.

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

	/* sucUnit registers */

	// SUCGPU:
	//   UTV:
	//     is the debug serial port (FIFO registers only) or the WebTV Smart Card interface
	//     one or the other is selected via two -bitb slots. One or the other will be selected (debug serial preferred) and the other is empty, if both -bitb slots aren't attached then both are empty.
	//   UTV Dev:
	//     is the hardmodem interface. Can be attached via -bitb or remains empty if there's no -bitb attachment.
	//   Others:
	//     is the debug serial port (FIFO registers only). Can be attached via -bitb or remains empty if there's no -bitb attachment.
	//
	// SUCSC0:
	//   UTV:
	//     is the satellite CA Smart Card interface. Can be attached via -bitb or faked if there's no -bitb attachment.
	//   UTV Dev:
	//     is the satellite CA Smart Card interface. Can be attached via -bitb or faked if there's no -bitb attachment.
	//   Others:
	//     is the WebTV Smart Card interface. Can be attached via -bitb or remains empty if there's no -bitb attachment.

	void reg_a000_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_TFFHR (write)
	uint32_t reg_a00c_r();                                                  // SUCGPU_TFFCNT (read)
	uint32_t reg_a010_r();                                                  // SUCGPU_TFFMAX (read)
	uint32_t reg_a040_r();                                                  // SUCGPU_RFFHR (read)
	uint32_t reg_a04c_r();                                                  // SUCGPU_RFFCNT (read)
	uint32_t reg_a050_r();                                                  // SUCGPU_RFFMAX (read)
	uint32_t reg_a054_r();                                                  // SUCGPU_RFFCR (read)
	void reg_a054_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_RFFCR (write)
	uint32_t reg_a0c0_r();                                                  // SUCGPU_RSRCR (read)
	void reg_a0c0_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_RSRCR (write)
	uint32_t reg_a100_r();                                                  // SUCGPU_MCD (read)
	void reg_a100_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_MCD (write)
	uint32_t reg_a104_r();                                                  // SUCGPU_SCD0 (read)
	void reg_a104_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_SCD0 (write)
	uint32_t reg_a108_r();                                                  // SUCGPU_SCD1 (read)
	void reg_a108_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_SCD1 (write)
	uint32_t reg_a184_r();                                                  // SUCGPU_LSCR (read)
	void reg_a184_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_LSCR (write)
	uint32_t reg_a188_r();                                                  // SUCGPU_LSTPBITS (read)
	void reg_a188_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_LSTPBITS (write)
	uint32_t reg_a200_r();                                                  // SUCGPU_ISR (read)
	void reg_a200_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_ISR (write)
	uint32_t reg_a204_r();                                                  // SUCGPU_ISR_R (read)
	uint32_t reg_a208_r();                                                  // SUCGPU_IER_S (read)
	void reg_a208_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_IER_S (write)
	uint32_t reg_a20c_r();                                                  // SUCGPU_IER_C (read)
	void reg_a20c_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_IER_C (write)
	uint32_t reg_a210_r();                                                  // SUCGPU_IER (read)
	void reg_a210_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_IER (write)
	void reg_a2b0_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_GPIOVAL_S (write)
	void reg_a2b4_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_GPIOVAL_C (write)
	uint32_t reg_a2b8_r();                                                  // SUCGPU_GPIOVAL (read)
	void reg_a2b8_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCGPU_GPIOVAL (write)

	void reg_a800_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_TFFHR (write)
	uint32_t reg_a80c_r();                                                  // SUCSC0_TFFCNT (read)
	uint32_t reg_a810_r();                                                  // SUCSC0_TFFMAX (read)
	uint32_t reg_a840_r();                                                  // SUCSC0_RFFHR (read)
	uint32_t reg_a84c_r();                                                  // SUCSC0_RFFCNT (read)
	uint32_t reg_a850_r();                                                  // SUCSC0_RFFMAX (read)
	uint32_t reg_a854_r();                                                  // SUCSC0_RFFCR (read)
	void reg_a854_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_RFFCR (write)
	uint32_t reg_a8c0_r();                                                  // SUCSC0_RSRCR (read)
	void reg_a8c0_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_RSRCR (write)
	uint32_t reg_a900_r();                                                  // SUCSC0_MCD (read)
	void reg_a900_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_MCD (write)
	uint32_t reg_a904_r();                                                  // SUCSC0_SCD0 (read)
	void reg_a904_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_SCD0 (write)
	uint32_t reg_a908_r();                                                  // SUCSC0_SCD1 (read)
	void reg_a908_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_SCD1 (write)
	uint32_t reg_a984_r();                                                  // SUCSC0_LSCR (read)
	void reg_a984_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_LSCR (write)
	uint32_t reg_a988_r();                                                  // SUCSC0_LSTPBITS (read)
	void reg_a988_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_LSTPBITS (write)
	uint32_t reg_aa00_r();                                                  // SUCSC0_ISR (read)
	void reg_aa00_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_ISR (write)
	uint32_t reg_aa04_r();                                                  // SUCSC0_ISR_R (read)
	uint32_t reg_aa08_r();                                                  // SUCSC0_IER_S (read)
	void reg_aa08_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_IER_S (write)
	uint32_t reg_aa0c_r();                                                  // SUCSC0_IER_C (read)
	void reg_aa0c_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_IER_C (write)
	void reg_aa10_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_IER (write)
	void reg_aab0_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_GPIOVAL_S (write)
	void reg_aab4_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_GPIOVAL_C (write)
	uint32_t reg_aab8_r();                                                  // SUCSC0_GPIOVAL (read)
	void reg_aab8_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U); // SUCSC0_GPIOVAL (write)

	/* modUnit registers */

	/* UTV dmaUnit registers */

	uint32_t reg_c020_r();
	void reg_c020_w(uint32_t data);
	uint32_t reg_c024_r();
	void reg_c024_w(uint32_t data);
	uint32_t reg_c028_r();
	void reg_c028_w(uint32_t data);
	uint32_t reg_c02c_r();
	void reg_c02c_w(uint32_t data);
	uint32_t reg_c040_r();
	void reg_c040_w(uint32_t data);
	uint32_t reg_c100_r();
	void reg_c100_w(uint32_t data);
	void utvdma_start();
	void utvdma_next();
	void utvdma_stop();

	/* Hardware modem registers */

	uint32_t reg_modem_0000_r();          // Modem I/O port base   (RBR/DLL read)
	void reg_modem_0000_w(uint32_t data); // Modem I/O port base   (THR/DLL write)
	uint32_t reg_modem_0004_r();          // Modem I/O port base+1 (IER/DLM read)
	void reg_modem_0004_w(uint32_t data); // Modem I/O port base+1 (IER/DLM write)
	uint32_t reg_modem_0008_r();          // Modem I/O port base+2 (IIR/FCR read)
	void reg_modem_0008_w(uint32_t data); // Modem I/O port base+2 (IIR/FCR write)
	uint32_t reg_modem_000c_r();          // Modem I/O port base+3 (LCR read)
	void reg_modem_000c_w(uint32_t data); // Modem I/O port base+3 (LCR write)
	uint32_t reg_modem_0010_r();          // Modem I/O port base+4 (MCR read)
	void reg_modem_0010_w(uint32_t data); // Modem I/O port base+4 (MCR write)
	uint32_t reg_modem_0014_r();          // Modem I/O port base+5 (LSR read)
	void reg_modem_0014_w(uint32_t data); // Modem I/O port base+5 (LSR write)
	uint32_t reg_modem_0018_r();          // Modem I/O port base+6 (MSR read)
	void reg_modem_0018_w(uint32_t data); // Modem I/O port base+6 (MSR write)
	uint32_t reg_modem_001c_r();          // Modem I/O port base+7 (SCR read)
	void reg_modem_001c_w(uint32_t data); // Modem I/O port base+7 (SCR write)
	uint8_t get_modem_iir();
	uint8_t get_wince_modem_iir(bool clear_threint);
	int get_wince_intrpt_r();

	/* IDE registers */

	uint32_t reg_ide_000000_r();          // IDE I/O port cs0[0] (data read)
	void reg_ide_000000_w(uint32_t data); // IDE I/O port cs0[0] (data write)
	uint32_t reg_ide_000004_r();          // IDE I/O port cs0[1] (error read)
	void reg_ide_000004_w(uint32_t data); // IDE I/O port cs0[1] (feature write)
	uint32_t reg_ide_000008_r();          // IDE I/O port cs0[2] (sector count read)
	void reg_ide_000008_w(uint32_t data); // IDE I/O port cs0[2] (sector count write)
	uint32_t reg_ide_00000c_r();          // IDE I/O port cs0[3] (sector number read)
	void reg_ide_00000c_w(uint32_t data); // IDE I/O port cs0[3] (sector number write)
	uint32_t reg_ide_000010_r();          // IDE I/O port cs0[4] (cylinder low read)
	void reg_ide_000010_w(uint32_t data); // IDE I/O port cs0[4] (cylinder low write)
	uint32_t reg_ide_000014_r();          // IDE I/O port cs0[5] (cylinder high read)
	void reg_ide_000014_w(uint32_t data); // IDE I/O port cs0[5] (cylinder high write)
	uint32_t reg_ide_000018_r();          // IDE I/O port cs0[6] (drive/head read)
	void reg_ide_000018_w(uint32_t data); // IDE I/O port cs0[6] (drive/head write)
	uint32_t reg_ide_00001c_r();          // IDE I/O port cs0[7] (drive/head read)
	void reg_ide_00001c_w(uint32_t data); // IDE I/O port cs0[7] (drive/head write)
	uint32_t reg_ide_400018_r();          // IDE I/O port cs1[6] (altstatus read)
	void reg_ide_400018_w(uint32_t data); // IDE I/O port cs1[6] (device control write)
	uint32_t reg_ide_40001c_r();          // IDE I/O port cs1[7] (device address read)
	void reg_ide_40001c_w(uint32_t data); // IDE I/O port cs1[7] (device address write)

};

DECLARE_DEVICE_TYPE(SOLO_ASIC, solo_asic_device)

#endif // MAME_WEBTV_SOLO_ASIC_H