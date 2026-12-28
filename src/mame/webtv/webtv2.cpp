// license: BSD-3-Clause
// copyright-holders: FairPlay137, wtvemac

// Description here

#include "emu.h"
#include "emuopts.h"

#include "bus/pc_kbd/keyboards.h"
#include "cpu/mips/mips3.h"
#include "machine/ds2401.h"
#include "machine/intelfsh.h"
#include "machine/nandflash.h"
#include "bus/ata/ataintf.h"
#include "mdoc.h"
#include "solo_asic.h"
#include "han_asic.h"
#include "fud_asic.h"
#include "hwd_avc.h"
#include "utv_pci_host.h"
#include "utv_ohci.h"
#include "wtvdbg.h"
#include "wtvport.h"
#include "wtvport_pekoe2.h"
#include "wtvport_printer.h"
#include "wtvlpthost.h"
#include "wtvlptprinter.h"
#include "bus/centronics/lptsocket.h"
#include "wtvpointer.h"
#include "wtvnet.h"
#include "wtvtuner.h"
#include "wtvvidstream.h"

#include "webtv.lh"

#include "main.h"
#include "screen.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <string_view>

class webtv2_state : public driver_device
{

public:

	static constexpr uint32_t WTVPORT_BASE        = 0x04800000;
	static constexpr uint32_t WTVPORT_MAX_DEVICES = 3;

	enum cpu_type_t : uint8_t
	{
		MIPS_R4640_BE,
		MIPS_R4640_LE,
		MIPS_RM5230_BE,
		MIPS_RM5230_LE,
		MIPS_RM5231_BE,
		MIPS_RM5231_LE
	};

	static constexpr XTAL CPU_112MHZ = XTAL(56'448'000) * 2;
	static constexpr XTAL CPU_167MHZ = XTAL(41'539'000) * 4;
	static constexpr XTAL CPU_150MHZ = XTAL(75'000'000) * 2;
	// *6 allows SOLO2 integer bus multipliers to divide this number cleanly since the 250MHz chip is used in SOLO2 boxes with X.5 multipliers
	// XTAL(41'539'000) * 6 is slightly slower than 250MHz but is pretty close
	// The exact math is in sysconfig_busspeed
	static constexpr XTAL CPU_250MHZ = XTAL(41'539'000) * 6;

	enum mem_size_t : uint32_t
	{
		MEM_0MB  = 0,
		MEM_1MB  = 1024 * 1024 *  1,
		MEM_2MB  = 1024 * 1024 *  2,
		MEM_4MB  = 1024 * 1024 *  4,
		MEM_8MB  = 1024 * 1024 *  8,
		MEM_16MB = 1024 * 1024 * 16,
		MEM_32MB = 1024 * 1024 * 32,
		MEM_64MB = 1024 * 1024 * 64
	};

	static constexpr uint32_t MAX_RAM_SIZE = mem_size_t::MEM_64MB;
	static constexpr uint32_t MAX_ROM_SIZE = mem_size_t::MEM_8MB;

	enum device_config_t : uint32_t
	{
		NONE              = 0x00000000,
		FUJITSU_1MB_FLASH = 0x00000001,
		AMD_2MB_FLASH     = 0x00000002,
		AMD_4MB_FLASH     = 0x00000004,
		MX_4MB_FLASH      = 0x00000008,
		FLASHROM          = FUJITSU_1MB_FLASH | AMD_2MB_FLASH | AMD_4MB_FLASH | MX_4MB_FLASH, // any of the flash chips above
		MASKROM           = 0x00000020,
		DISK              = 0x00000040,
		FLASHDISK         = 0x00000080,
		HWMODEM           = 0x00000200,
		SWMODEM           = 0x00000400,
		WEBTV_PORT        = 0x00000800,
		ESTAR_SAT_TUNER   = 0x00001000,
		L64734_SAT_TUNER  = 0x00002000, // L64734 tuner. L64734 was used in retail boxes but had dendrite corrosion that fubared the chip over time.
		CX24110_SAT_TUNER = 0x00004000, // CX24110 tuner used in later boxes. Found in a prototype box used during development.
		NTSCM_CBL_TUNER   = 0x00008000,
		NTSCJ_CBL_TUNER   = 0x00010000,
		BT827_MEDIA_IN    = 0x00020000,
		BT835_MEDIA_IN    = 0x00040000,
		FUD               = 0x00080000,
		USB               = 0x00100000,
		PEKOE             = 0x00200000,
		HWD_AVC           = 0x00400000,
		BANK0_IS_DIAG     = 0x10000000,
		BANK0_IS_BFE      = 0x20000000,
		CUSTOM_ADDRMAP    = 0x80000000
	};

	static constexpr XTAL AUD_44kHZ = XTAL(44'100);
	static constexpr XTAL AUD_48kHZ = XTAL(48'000);

	webtv2_state(const machine_config& mconfig, device_type type, const char* tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_mainram(*this, "mainram"), // shared pointer to ram()
		m_soloasic(*this, "solo"),
		m_serial_id(*this, "serial_id"),
		m_nvram(*this, "nvram"),
		m_bank0_flash0(*this, "bank0_flash0"), // labeled U0501, contains upper bits
		m_bank0_flash1(*this, "bank0_flash1"), // labeled U0502, contains lower bits
		m_bank1_flash0(*this, "bank1_flash0"), // labeled U0503, contains upper bits
		m_bank1_flash1(*this, "bank1_flash1"), // labeled U0504, contains lower bits
		m_mdoc(*this, "mdoc"),
		m_naked_nand(*this, "naked_flash0"),
		m_flashdisk_cfg(*this, "flashdisk_cfg"),
		m_ata(*this, "ata"),
		m_hanasic(*this, "han"),
		m_pcihost(*this, "pci:host"),
		m_fudasic(*this, "pci:13.0"),
		m_usb(*this, "pci:14.0"),
		m_tuner(*this, "tuner"),
		m_l64734_tun0(*this, "l64734_tun0"),
		m_l64734_tun1(*this, "l64734_tun1"),
		m_cx24110_tun0(*this, "cx24110_tun0"),
		m_cx24110_tun1(*this, "cx24110_tun1"),
		m_bt827_in(*this, "bt827_in"),
		m_bt835_in(*this, "bt835_in"),
		m_hwd_mpegenc(*this, "hwd_mpegenc"),
		m_hwd_hubby(*this, "hwd_hubby"),
		m_pekoe(*this, "pekoe"),
		m_wtvport(*this, "wtvport"),
		m_pointer(*this, "pointer")
	{
	}

	void base_init();

	void webtv2_lc2(machine_config& config);
	void webtv2_jpp(machine_config& config);
	void webtv2_jpc(machine_config& config);
	void webtv2_derby(machine_config& config);
	void webtv2_wld(machine_config& config);
	void webtv2_newplus(machine_config& config);
	void webtv2_newclsc(machine_config& config);
	void webtv2_estar(machine_config& config);
	void webtv2_utv(machine_config& config);
	void webtv2_hwd(machine_config& config);
	void webtv2_utvdev1(machine_config& config);

protected:

	virtual void device_validity_check(validity_checker &valid) const override;
	virtual void device_resolve_objects() override;
	virtual void machine_start() override;
	virtual void machine_reset() override;

private:

	required_device<mips3_device> m_maincpu;
	required_shared_ptr<uint32_t> m_mainram;

	required_device<solo_asic_device> m_soloasic;
	required_device<ds2401_device> m_serial_id;
	required_device<i2cmem_device> m_nvram;

	optional_device<intelfsh16_device> m_bank0_flash0;
	optional_device<intelfsh16_device> m_bank0_flash1;
	optional_device<intelfsh16_device> m_bank1_flash0;
	optional_device<intelfsh16_device> m_bank1_flash1;

	optional_device<mdoc_collection> m_mdoc;
	optional_device<nand_device> m_naked_nand;
	optional_ioport m_flashdisk_cfg;

	optional_device<ata_interface_device> m_ata;

	optional_device<han_asic_device> m_hanasic;
	optional_device<utv_pci_host_device> m_pcihost;
	optional_device<fud_asic_device> m_fudasic;
	optional_device<utv_ohci_device> m_usb;

	optional_device<generic_tuner_device> m_tuner;
	optional_device<l64734_tuner_device> m_l64734_tun0;
	optional_device<l64734_tuner_device> m_l64734_tun1;
	optional_device<cx24110_tuner_device> m_cx24110_tun0;
	optional_device<cx24110_tuner_device> m_cx24110_tun1;

	optional_device<bt827_decoder_device> m_bt827_in;
	optional_device<bt835_decoder_device> m_bt835_in;

	optional_device<hwd_mpegenc_device> m_hwd_mpegenc;
	optional_device<hwd_hubby_device> m_hwd_hubby;

	optional_device<wtvdbg_pekoe_device> m_pekoe;

	optional_device<wtvport_device> m_wtvport;

	optional_device<wtvpointer_device> m_pointer;

	mem_size_t m_ram_size = MEM_8MB;
	mem_size_t m_rom_size = MEM_2MB;
	mem_size_t m_flash_size = MEM_0MB;
	cpu_type_t m_cpu_type = MIPS_R4640_BE;
	uint32_t m_chip_id = 0x00000000;
	uint32_t m_sys_config = 0x00000000;
	uint32_t m_device_config = DISK | HWMODEM | NTSCM_CBL_TUNER | BT827_MEDIA_IN | WEBTV_PORT;

 	uint32_t m_reset_count;

	// These help us find the WinCE ROM TOC, allows me to lookup DLLs and EXEs I need to scan for.
	// We're doing a lookup to speed up MAME during idle WinCE loops (MIPS doesn't have a halt instruction like x86 to know when we're idle)
	static constexpr uint32_t UTV_ROM_SIGNATURE        = 0x43454345; // ECEC
	static constexpr uint32_t UTV_ROMHDR_TOC_OFFSET    = 0x54;
	static constexpr uint32_t UTV_TOC_ENTRY_SIZE_BYTES = 0x20;
	static constexpr uint32_t UTV_O32_COMPRESSED       = 0x00002000; // we skip compressed TOC entries
	static constexpr uint32_t UTV_SLOT1_BASE           = 0x02000000; // needed to translate mapped dll addresses for Windows CE
	static constexpr uint32_t UTV_PAGE_SIZE_BYTES      = 0x1000; // 4kB pages

	// Below allows us to break out of the CPU to hand host execution time to other things while WinCE is in a wait loop.
	// Allows us to spend time in audio timeers, SOLO timers etc... instead of consuming a lot of time in the MAME's MIPS3 DRC.
	// MIPS3 doesn't know if we're stuck in a regular loop or a waiting loop so this (add_drc_wait_loop) allows us to specify we can break out of the loop.
	// When these are executed millions of times it can net a significant savings.

	// From what I can see the UltimateTV uses the same loop assembly for every build
	// So I'm searching for this code to inject a waiting loop check marker:

	// This is a loop inside nk.exe that finds threads that need to be executed.
	// WinCE will context switch to that thread and start executing.
	// We break out @ the call to OEMIdle
	static constexpr uint32_t UTV_SCHEDULER_LOOP[] = {
		0x40806000, // mtc0  zero, Status       ; turns interrupts off
		0x00000000, // nop
		0x00000000, // nop
		0x00000000, // nop
		0x8402d884, // lh    v0, -0x277c(zero)  ; WinCE's KData 16-bit value @ 0xffffd884
		0x8c04d890, // lw    a0, -0x2770(zero)  ; WinCE's KData 32-bit value @ 0xffffd890
		0x1c400003, // bgtz  v0, not_idle
		0x00000000, // nop
		0x0c000000, // jal   OEMIdle            ; (UTV_SCHEDULER_LOOP_JAL_IDX) this is what we'd skip
		0x00000000, // nop
		// not_idle:
		0x8c04d890, // lw    a0, -0x2770(zero)  ; WinCE's KData 32-bit value @ 0xffffd890
		0x0000d825, // move  k1, zero
		0x34840001, // ori   a0, a0, 1
		0x08000000, // j     scheduler loop     ; (UTV_SCHEDULER_LOOP_J_IDX)
		0x40846000  // mtc0  a0, Status         ; [delay slot] turns interrupts back on
	};
	// Code at these indexes into UTV_SCHEDULER_LOOP are different per WinCE build, so they need to be checked differently (vs just a byte comparison from UTV_SCHEDULER_LOOP)
	static constexpr uint32_t UTV_SCHEDULER_LOOP_JAL_IDX  = 8;
	static constexpr uint32_t UTV_SCHEDULER_LOOP_J_IDX    = 13;

	// This is a loop inside atadiskav.dll that we can skip while the disk is busy.
	// This provides a bigger savings than UTV_SCHEDULER_LOOP since the disk spends a lot of CPU time waiting.
	// We break out @ the andi instruction
	static constexpr uint32_t UTV_ATA_BUSY_LOOP[] = {
		0xafae0004, // sw    t6, 4(sp)          ; write ATA alternate status into the stack (@ 4(sp))
		0x8faf0004, // lw    t7, 4(sp)          ; t7 = ATA alternate status
		0x31f80080, // andi  t8, t7, 0x80       ; 0x80=ATA is busy so t8 = (t7 & 0x80) => ATA has a busy status if == 0x80 or nonzero
		0x5700fffc, // bnezl t8, loop           ; If we're busy (t8 not equal to zero) then  jump to loop
		0x904e001c  // lbu   t6, 0x1c(v0)       ; [delay slot] read raw ATA alternate status again from the hardware register
	};
	static constexpr uint32_t UTV_ATA_BUSY_LOOP_WAIT_IDX = 2;

	offs_t m_utv_sched_pc = 0x00000000;
	offs_t m_utv_oemidle_pc = 0x00000000;
	offs_t m_utv_ata_loop_pc = 0x00000000;

	bool has(uint32_t device_flags) const { return (m_device_config & device_flags) != 0; }
	bool has_han() const { return (m_sys_config & SYSCONFIG_BRDTYPE_MASK) == SYSCONFIG_BRDTYPE_WEBSTAR; } // Echostar/wtv2esr box

	void reset_hack(int state);

	void build_webtv_device(machine_config &config, cpu_type_t cpu, XTAL cpu_clock, mem_size_t ram_size, mem_size_t rom_size, uint32_t chip_id, uint32_t sys_config, uint32_t device_config, XTAL aud_clock = AUD_44kHZ);
	void base_addrmap(address_map &map);

	void build_rio_bus(machine_config &config);
	template <typename T> void add_flashrom_array(machine_config &config, const T &type, mem_size_t size);
	void build_flashrom_array(machine_config &config);
	uint32_t bank0_flash_r(offs_t offset);
	void bank0_flash_w(offs_t offset, uint32_t data);
	uint32_t bank1_flash_r(offs_t offset);
	void bank1_flash_w(offs_t offset, uint32_t data);
	void install_flashdisk();
	uint32_t naked_nand_r(offs_t offset);
	void naked_nand_w(offs_t offset, uint32_t data);

	void build_expansion_bus(machine_config &config);
	void wtvport_timeout(offs_t offset, uint32_t data);

	void build_iic_bus(machine_config &config);
	uint8_t iic_sda_r();
	void iic_sda_w(uint8_t sda);

	void build_pci_bus(machine_config &config);

	void setup_fartapi(machine_config &config);

	uint32_t utv_read_uint32(offs_t addr) const;
	uint8_t utv_read_uint8(offs_t addr) const;
	void utv_wait_reset();
	bool utv_find_wait_loops();
	bool utv_sched_idle_check();
	bool utv_ata_bsy_wait_check();

	emu_timer *m_utv_wince_scan = nullptr;
	TIMER_CALLBACK_MEMBER(utv_wince_scan);

};

// This checks if the device_config, cpu etc... matches what is set in chip_id and sys_config
void webtv2_state::device_validity_check(validity_checker &valid) const
{
	driver_device::device_validity_check(valid);

	const bool cpu_is_r4640 = (m_cpu_type == MIPS_R4640_BE || m_cpu_type == MIPS_R4640_LE);
	const bool cpu_is_be = (m_cpu_type == MIPS_R4640_BE || m_cpu_type == MIPS_RM5230_BE || m_cpu_type == MIPS_RM5231_BE);

	const uint32_t asic = m_chip_id & CHIPID_ASIC_MASK;
	const bool has_solo2 = (asic == CHIPID_ASIC_SOLO2 || asic == CHIPID_ASIC_UTVDEV);

	if (cpu_is_r4640 != ((m_sys_config & SYSCONFIG_CPU4640) != 0))
		osd_printf_error("CPU type doesn't match SYSCONFIG_CPU4640 setting\n");

	if (cpu_is_be != ((m_sys_config & SYSCONFIG_BIG_ENDIAN) != 0))
		osd_printf_error("CPU endianness doesn't match SYSCONFIG_BIG_ENDIAN\n");

	if (std::popcount(m_device_config & FLASHROM) > 1)
		osd_printf_error("More than one FLASHROM chip type is set\n");

	if (!has(MASKROM | FLASHROM))
		osd_printf_error("Needs MASKROM or a FLASHROM chip to boot from\n");

	if (m_sys_config & SYSCONFIG_FLASH)
	{
		if (has(DISK))
			osd_printf_error("DISK is set but m_sys_config says there's no hard disk\n");

		if (!has(FLASHDISK | FLASHROM))
			osd_printf_error("SYSCONFIG_FLASH is set but there's no FLASHDISK or FLASHROM chip\n");
	}
	else
	{
		if (!has(DISK))
			osd_printf_error("DISK isn't set but m_sys_config says there's a hard disk\n");

		if (has(FLASHDISK))
			osd_printf_error("FLASHDISK is set but SYSCONFIG_FLASH isn't\n");
	}

	if (has(FUD) != has_solo2)
		osd_printf_error("FUD should be set only when the CHIPID is CHIPID_ASIC_SOLO2 or CHIPID_ASIC_UTVDEV\n");

	if (has(USB) && !has(FUD))
		osd_printf_error("USB needs FUD\n");

	if (has(HWMODEM) && has(SWMODEM))
		osd_printf_error("HWMODEM and SWMODEM can't both be set\n");
}

void webtv2_state::device_resolve_objects()
{
	game_driver driver = machine().system();

	uint32_t drcopts = MIPS3DRC_FASTEST_OPTIONS;
	if(!has(FUD))
		drcopts |= MIPS3DRC_INVARIANT_FASTRAM | MIPS3DRC_SMC_CHECK_PVARI;
	else if(strcmp(driver.name, "wtv2wld") != 0)
		drcopts |= MIPS3DRC_SMC_CHECK_PVARI;

	m_maincpu->mips3drc_set_options(drcopts);

	uint32_t usable_ram_size = std::min((uint32_t)m_ram_size, MAX_RAM_SIZE);
	// FUD is mapped to RAM, so this walks around that address map. Used in the UTV
	const uint32_t FUD_ADDRSPACE_START = 0x00800cf0;
	const uint32_t FUD_ADDRSPACE_END   = 0x00800cff;
	if (has(FUD) && usable_ram_size > FUD_ADDRSPACE_START)
	{
		m_maincpu->add_fastram(0x00000000, FUD_ADDRSPACE_START - 1, false, m_mainram);

		if (usable_ram_size > FUD_ADDRSPACE_END)
			m_maincpu->add_fastram(FUD_ADDRSPACE_END + 1, (usable_ram_size - 1), false, &m_mainram[(FUD_ADDRSPACE_END + 1) / 4]);
	}
	else
	{
		m_maincpu->add_fastram(0x00000000, (usable_ram_size - 1), false, m_mainram);
	}
}

void webtv2_state::base_init()
{
	//
}

void webtv2_state::machine_start()
{
	m_reset_count = 0x00000000;

	if (has(FUD))
	{
		m_utv_wince_scan = timer_alloc(FUNC(webtv2_state::utv_wince_scan), this);

		machine().save().register_postload(save_prepost_delegate(FUNC(webtv2_state::utv_wait_reset), this));
	}
}

void webtv2_state::machine_reset()
{
	m_reset_count++;

	install_flashdisk();

	if (m_utv_wince_scan)
		utv_wait_reset();

	game_driver driver = machine().system();

	if (m_reset_count <= 3 && has(FUD))
	{
		popmessage("NOTE: Startup may take several minutes.\nPress F1 to power on once the power LED stops blinking.\n");
	}
	else if (m_reset_count == 1)
	{
		if ((strcmp(driver.name, "wtv2jpc") == 0 || strcmp(driver.name, "wtv2jpp") == 0) && (m_serial_id->direct_read(4) & 0xf0) == 0x10)
			popmessage("NOTE: Press F1 to power on once the power LED stops blinking.\nAlso, your Philips Magnavox SSID may cause connection issues. Try enabling audible dialing or connecting from the minibrowser if you have issues.");
		else
			popmessage("NOTE: Press F1 to power on once the power LED stops blinking.");
	}
}

void webtv2_state::reset_hack(int state)
{
	if (state && has_han())
		m_hanasic->prepare_for_reset();
}

void webtv2_state::build_webtv_device(machine_config &config, cpu_type_t cpu, XTAL cpu_clock, mem_size_t ram_size, mem_size_t rom_size, uint32_t chip_id, uint32_t sys_config, uint32_t device_config, XTAL aud_clock)
{
	m_ram_size = ram_size;
	m_rom_size = rom_size;
	m_flash_size = MEM_0MB;
	m_cpu_type = cpu;
	m_chip_id = chip_id;
	m_sys_config = sys_config;
	m_device_config = device_config;

	const bool is_utv = has(FUD);

	config.set_default_layout(layout_webtv);

	if (cpu == MIPS_R4640_BE)
		R4640BE(config, m_maincpu, cpu_clock);
	else if (cpu == MIPS_R4640_LE)
		R4640LE(config, m_maincpu, cpu_clock);
	else if (cpu == MIPS_RM5230_BE || cpu == MIPS_RM5231_BE)
		RM5230BE(config, m_maincpu, cpu_clock);
	else if (cpu == MIPS_RM5230_LE || cpu == MIPS_RM5231_LE)
		RM5230LE(config, m_maincpu, cpu_clock);

	m_maincpu->set_icache_size(0x2000);
	m_maincpu->set_dcache_size(0x2000);

	// Using a generous DRC cache for WinCE platforms.
	if (is_utv || cpu == MIPS_RM5230_LE || cpu == MIPS_RM5231_LE)
		m_maincpu->set_drc_cache_size(256 * 1024 * 1024);
	// Using the default 32MB for other boxes.
	else
		m_maincpu->set_drc_cache_size(32 * 1024 * 1024);

	// Reduce DRC cache clears
	// LC2 DOOM
	m_maincpu->add_cacheinval_skipped_pc(0x806abc1c);
	m_maincpu->add_cacheinval_skipped_pc(0x806abacc);
	// Echostar DOOM (not used but added anyway)
	m_maincpu->add_cacheinval_skipped_pc(0x80ebc5c8);
	m_maincpu->add_cacheinval_skipped_pc(0x80ebc470);

	if (!has(CUSTOM_ADDRMAP))
		m_maincpu->set_addrmap(AS_PROGRAM, &webtv2_state::base_addrmap);

	XTAL bus_clock = sysconfig_busspeed(cpu_clock, sys_config);

	m_maincpu->set_system_clock(bus_clock.value());

	const bool softmodem_enabled = has(SWMODEM);

	SOLO_ASIC(config, m_soloasic, bus_clock, chip_id, sys_config, aud_clock.value(), softmodem_enabled, is_utv);
	m_soloasic->set_serial_id(m_serial_id);
	m_soloasic->set_ata(m_ata);
	m_soloasic->reset_hack_callback().set(FUNC(webtv2_state::reset_hack));
	m_soloasic->sda_r_callback().set(FUNC(webtv2_state::iic_sda_r));
	m_soloasic->sda_w_callback().set(FUNC(webtv2_state::iic_sda_w));

	// This connects PP_* lines
	auto pport_device_options = [] (device_slot_interface &slot) {
#ifndef WTV_RELEASE
		centronics_devices(slot);
#endif
		slot.option_add("deskjet6xx", WTV_LPT_DESKJET);
		slot.option_add("socket", LPT_SOCKET);
#if defined(__linux__)
		slot.option_add("hostlpt", WTV_LPT_HOST);
#endif
	};
	m_soloasic->connect_pport_centronics(config, "pport", pport_device_options, nullptr);

	// This connects SOLO's RIO_* lines to different devices
	build_rio_bus(config);

	// This connects SOLO's RIO_EXP_* lines to different devices
	build_expansion_bus(config);

	// This connects SOLO's IIC_CLK and IIC_DATA lines to different devices
	build_iic_bus(config);

	// This connects SOLO's ID_DATA one-wire line to the DS2401 chip
	DS2401(config, m_serial_id, 0);

	// Appears to be directly on the CPU bus instead of any SOLO bus (RIO, expansion etc...)
	if (has_han())
	{
		HAN_ASIC(config, m_hanasic);
		m_hanasic->set_ata(m_ata);
	}

	// UltimateTV boxes have a FUD chips that provide a PCI bus
	if (has(FUD))
		build_pci_bus(config);

	// This allows mouse and ethernet networking support via an in-memory API in MAME
	// Requires a custom approm and isn't really compatible with hardware
	setup_fartapi(config);
}

void webtv2_state::base_addrmap(address_map &map)
{
	// The Echostar firmware TLB table maps virtual 0x10000000 to physical 0x80000000 so bit 31 needs to be available
	map.global_mask(has_han() ? 0x9fffffff : 0x1fffffff);

	uint32_t usable_ram_size = std::min((uint32_t)m_ram_size, MAX_RAM_SIZE);
	if (usable_ram_size == MAX_RAM_SIZE)
		map(0x00000000, (usable_ram_size - 1)).ram().share("mainram");
	else
		map(0x00000000, (usable_ram_size - 1)).ram().mirror(MAX_RAM_SIZE - usable_ram_size).share("mainram");

	map(0x04000000, 0x0400ffff).m(m_soloasic, FUNC(solo_asic_device::map));

	if (m_flash_size > 0)
	{
		if (has(BANK0_IS_DIAG))
			map(0x1f400000, 0x1fffffff).rw(FUNC(webtv2_state::bank0_flash_r), FUNC(webtv2_state::bank0_flash_w)).mask(m_flash_size - 1).share("bank0");
		else
			map(0x1f000000, 0x1f3fffff).rw(FUNC(webtv2_state::bank0_flash_r), FUNC(webtv2_state::bank0_flash_w)).mask(m_flash_size - 1).share("bank0");
	}

	uint32_t usable_rom_size = std::min((uint32_t)m_rom_size, MAX_ROM_SIZE);
	uint32_t rom_adr_start = 0x1f800000;
	if (has(BANK0_IS_BFE))
		rom_adr_start = 0x1fc00000;
	uint32_t rom_adr_end = rom_adr_start + (usable_rom_size - 1);
	if (has(MASKROM) && (usable_rom_size == MAX_ROM_SIZE || has(BANK0_IS_DIAG) || has(BANK0_IS_BFE)))
		map(rom_adr_start, rom_adr_end).region("bank1", 0x000000).rom();
	else if (has(MASKROM))
		map(rom_adr_start, rom_adr_end).region("bank1", 0x000000).rom().mirror(MAX_ROM_SIZE - usable_rom_size);
	else if (has(BANK0_IS_DIAG) || has(BANK0_IS_BFE))
		map(rom_adr_start, rom_adr_end).rw(FUNC(webtv2_state::bank1_flash_r), FUNC(webtv2_state::bank1_flash_w)).share("bank1");
	else
		map(rom_adr_start, 0x1fffffff).rw(FUNC(webtv2_state::bank1_flash_r), FUNC(webtv2_state::bank1_flash_w)).mask(usable_rom_size - 1).share("bank1");

	if (has(DISK))
	{
		if (has_han())
			map(0x80000000, 0x800003ff).m(m_hanasic, FUNC(han_asic_device::map));
		else
			map(0x1e400000, 0x1e80001f).m(m_soloasic, FUNC(solo_asic_device::ide_map));

		// There's another internal SOLO IDE controller @ 0x1d400000 with RIO device 2 interrupts.
		// If you want to define another IDE drive you can use a custom addrmap for the device.
	}

	if (has(HWMODEM) && !has(L64734_SAT_TUNER | CX24110_SAT_TUNER))
		map(0x1e000000, 0x1e00001f).m(m_soloasic, FUNC(solo_asic_device::hardware_modem_map));

	if (has(PEKOE))
	{
		map(0x00f00000, 0x00f0001f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
		map(0x04800000, 0x0480001f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
		map(0x04804000, 0x0480401f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
		map(0x04f00000, 0x04f0001f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
	}

	if (has(FUD))
	{
		map(0x00800cf0, 0x00800cff).m(m_pcihost, FUNC(utv_pci_host_device::config_access_map));
		map(0x10000cf0, 0x10000cff).m(m_pcihost, FUNC(utv_pci_host_device::config_access_map));
	}

	if (has(HWD_AVC))
		map(hwd_mpegenc_device::DEFAULT_BUS_BASE, hwd_mpegenc_device::DEFAULT_BUS_BASE + (hwd_mpegenc_device::DEFAULT_BUS_SIZE - 1)).m(m_hwd_mpegenc, FUNC(hwd_mpegenc_device::map));
}

//
// SOLO RIO Bus
//
// RIO Device 0: 0x1e000000-0x1e3fffff
//                  LC2 hardware modem
// RIO Device 1: 0x1e400000-0x1e7fffff
//                  Primary LC2/UTV IDE, main registers. RIO_DINT[1] attached for the primary IDE
// RIO Device 2: 0x1e800000-0x1ebfffff
//                  Primary LC2/UTV IDE, alternate registers registers (@ 0x1e800018)
// RIO Device 3: 0x1ec00000-0x1effffff
//                  Flash disk: wtv2npl (LC2.5) and wtv2ncl (BPS) DiskOnChip OR wtv2npl (LC2.5) naked NAND. wtv2ncl (BPS) naked NAND gets mapped differently.
// RIO Device 4: 0x1d000000-0x1d3fffff
//                  Not known to be used
// RIO Device 5: 0x1d400000-0x1d7fffff
//                  Secondary LC2 IDE, main registers. RIO_DINT[5] attached for the secondary IDE
// RIO Device 6: 0x1d800000-0x1dbfffff
//                  Secondary LC2 IDE, alternate registers registers (@ 0x1e800018)
//                  wtv2hwd uses this for its MPEG encoder @ 0x1d800000-0x1d80001f
// RIO Device 7: 0x1dc00000-0x1dffffff
//                  Not known to be used
//
// ROM banks:
//   Bank 0 [ROML]:
//     0x1f000000-0x1f3fffff / 0x9f000000-0x9f3fffff / 0xbf000000-0xbf3fffff
//       Typically FLASHROM
//  Diagnostic Space:
//     0x1f400000-0x1f7fffff / 0x9f400000-0x9f7fffff / 0xbf400000-0xbf7fffff
//       Extra 4MB space. Named "Diagnostic Space" in SOLO_ASIC_Programmer_Model.pdf
//       wtv2wld's flash chips are mapped here
//       wtv2ncl's Naked NAND is mapped here
//   Bank 1 [ROMU]:
//     0x1f800000-0x1fffffff / 0x9f800000-0x9fffffff / 0xbf800000-0xbfffffff
//       MASKROM or FLASHROM, CPU reset vector @ 0x1fc00000
//
// Default RIO address (and CE on the SOLO2) levels are strapped on the board and are used to set the SYSCONFIG value
//

void webtv2_state::build_rio_bus(machine_config &config)
{
	// Mask ROM chips live here too but in MAME they're setup via a ROM_REGION
	build_flashrom_array(config);

	// IDE disk
	if (has(DISK))
	{
		ATA_INTERFACE(config, m_ata).options(ata_devices, "hdd", nullptr, true);

		// The wtv2esr IDE is behind HAN instead of sitting directly on the RIO bus
		if (has_han())
		{
			m_ata->irq_handler().set(m_hanasic, FUNC(han_asic_device::irq_ide1_w));
		}
		else
		{
			m_ata->irq_handler().set(m_soloasic, FUNC(solo_asic_device::irq_ide1_w));
			m_ata->dmarq_handler().set(m_soloasic, FUNC(solo_asic_device::dmarq_ide1_w));
		}
	}

	// Flash NAND chips
	if (has(FLASHDISK))
	{
		// DOC2000-style chip
		MDOC_COLLECTION(config, m_mdoc, 0, [](mdoc_collection &mdoc, machine_config &dconfig) {
			mdoc.add_chip(dconfig, 0, 0, MD2810_D08);
		});

		// Naked NAND style chip
		TOSHIBA_TC58V64BFT(config, m_naked_nand);
		m_naked_nand->rnb_wr_callback().set(m_soloasic, FUNC(solo_asic_device::nand_rb_w));
	}

	// Hollywood MPEG encoder
	if (has(HWD_AVC))
		HWD_MPEGENC(config, m_hwd_mpegenc);
}

//
// WebTV can store the approm across flash chips. The approm firmware is upgradable over a network.
//
// There's two 16-bit flash chips striped across a 32-bit bus. The chip with the upper 16-bits is labeled U0501, and lower is U0502.
//
// WebTV supports flash configurations to allow 1MB (2 x 4Mbit chips), 2MB (2 x 8Mbit chips) and 4MB (2 x 16Mbit chips) approm images.
// The 1MB flash configuration seems possible but it's unknown if it was used, 2MB flash configuration was released to the public
// and it seemed a 4MB flash configuration was used for debug builds during approm development, for a prototype Japan box and for the WLD100 box.
//
// The flash chips are usually addressed as "bank0" which gives a max of 4MB of flash. That can be doubled up to 8MB if you use "bank1" which is
// usually reserved for the BootROM on mask ROM chips.
//
// 1MB:          AM29F400AT  + AM29F400AT (citation needed)
// Production:   AM29F800BT  + AM29F800BT
// 4MB debug/JP: MX29F1610   + MX29F1610  (citation needed)
// 8MB WLD100:   AM29LV160BB + AM29LV160BB (x2 across bank1 for 8MB)
//
// WebTV supported SO-44 flash chips:
//
// Fujitsu:
//    MBM29F400B:  bottom bs, 5v 4Mbit  device id=0x22ab
//    MBM29F400T:  top bs,    5v 4Mbit  device id=0x2223 (have MAME support)
//    MBM29F800B:  bottom bs, 5v 8Mbit  device id=0x2258
//    MBM29F800T:  top bs,    5v 8Mbit  device id=0x22d6
//
// AMD:
//    AM29F400AB:  bottom bs, 5v 4Mbit  device id=0x22ab
//    AM29F400AT:  top bs,    5v 4Mbit  device id=0x2223
//    AM29F800BB:  bottom bs, 5v 8Mbit  device id=0x2258 (have MAME support)
//    AM29F800BT:  top bs,    5v 8Mbit  device id=0x22d6
//    AM29LV160BT: top bs,    3v 16Mbit device id=0x22c4
//    AM29LV160BB: bottom bs, 3v 16Mbit device id=0x22c4 (have MAME support)
//
// Macronix:
//    MX29F1610:   top bs,    5v 16Mbit device id=0x00f1 (have MAME support)
//
// bank0_flash0 = U0501
// bank0_flash1 = U0502
// bank1_flash0 = U0503 (if flash, usually ROM)
// bank1_flash1 = U0504 (if flash, usually ROM)
//
// NOTE: if you dump these chips you may need to byte swap the output.
//       The bus is big-endian when the CPU is in big-endian mode.
//

template <typename T>
void webtv2_state::add_flashrom_array(machine_config &config, const T &type, mem_size_t size)
{
	type(config, m_bank0_flash0, 0);
	type(config, m_bank0_flash1, 0);

	m_flash_size = size;

	// Flash in bank1 only works if there's flash in bank0
	// This is just a requirment for this MAME driver, not nessisarly for hardware.
	if (!has(MASKROM))
	{
		type(config, m_bank1_flash0, 0);
		type(config, m_bank1_flash1, 0);
	}
}

void webtv2_state::build_flashrom_array(machine_config &config)
{
	if (has(FUJITSU_1MB_FLASH))
		add_flashrom_array(config, FUJITSU_29F400T_16BIT, MEM_1MB);
	else if (has(AMD_2MB_FLASH))
		add_flashrom_array(config, AMD_29F800B_16BIT, MEM_2MB);
	else if (has(AMD_4MB_FLASH))
		add_flashrom_array(config, AMD_29LV160B_16BIT, MEM_4MB);
	else if (has(MX_4MB_FLASH))
		add_flashrom_array(config, MACRONIX_29F1610_16BIT, MEM_4MB);
}

uint32_t webtv2_state::bank0_flash_r(offs_t offset)
{
	uint16_t upper_value = m_bank0_flash0->read(offset);
	uint16_t lower_value = m_bank0_flash1->read(offset);

	if (m_maincpu->get_endianness() == ENDIANNESS_BIG)
		return (upper_value << 0x10) | (lower_value << 0x00);
	else
		return (lower_value << 0x10) | (upper_value << 0x00);
}

void webtv2_state::bank0_flash_w(offs_t offset, uint32_t data)
{
	uint16_t upper_value = data >> 0x10;
	uint16_t lower_value = data >> 0x00;

	if (m_maincpu->get_endianness() == ENDIANNESS_BIG)
	{
		m_bank0_flash0->write(offset, upper_value & 0xffff);
		m_bank0_flash1->write(offset, lower_value & 0xffff);
	}
	else
	{
		m_bank0_flash0->write(offset, lower_value & 0xffff);
		m_bank0_flash1->write(offset, upper_value & 0xffff);
	}
}

uint32_t webtv2_state::bank1_flash_r(offs_t offset)
{
	uint16_t upper_value = m_bank1_flash0->read(offset);
	uint16_t lower_value = m_bank1_flash1->read(offset);

	if (m_maincpu->get_endianness() == ENDIANNESS_BIG)
		return (upper_value << 0x10) | (lower_value << 0x00);
	else
		return (lower_value << 0x10) | (upper_value << 0x00);
}

void webtv2_state::bank1_flash_w(offs_t offset, uint32_t data)
{
	uint16_t upper_value = data >> 0x10;
	uint16_t lower_value = data >> 0x00;

	if (m_maincpu->get_endianness() == ENDIANNESS_BIG)
	{
		m_bank1_flash0->write(offset, upper_value & 0xffff);
		m_bank1_flash1->write(offset, lower_value & 0xffff);
	}
	else
	{
		m_bank1_flash0->write(offset, lower_value & 0xffff);
		m_bank1_flash1->write(offset, upper_value & 0xffff);
	}
}

// This is called on reset sets up either a naked NAND flash or DOC nand depending on what's set in the input port (and this is a flashdisk box)
void webtv2_state::install_flashdisk()
{
	if (has(FLASHDISK))
	{
		address_space &space = m_maincpu->space(AS_PROGRAM);

		// SPOT version 8 == dinky chip in the BPS
		const bool spotver8 = (m_chip_id & (CHIPID_ASIC_MASK | CHIPID_REV_MASK)) == CHIPID_ASIC_DINKY;
		const bool use_naked_nand = m_flashdisk_cfg.read_safe(0) & 0x01;

		const offs_t rio_doc2k_base = 0x1ec00000;
		const offs_t rio_doc2k_size = 0x00008000;
		space.unmap_readwrite(rio_doc2k_base, rio_doc2k_base + (rio_doc2k_size - 1));
		m_mdoc->set_nvram_save(!use_naked_nand);

		// NOTE: if SPOT version == 8 it sets a gUsingDinkyNakedNAND global value inside flRegisterComponents->flRegisterDOCSOC since the RIO base is different.
		const offs_t rio_nnand_base = spotver8 ? 0x1f400000 : 0x1ec00000;
		const offs_t rio_nnand_size = 0x00000020;
		space.unmap_readwrite(rio_nnand_base, rio_nnand_base + (rio_nnand_size - 1));
		m_naked_nand->set_nvram_save(use_naked_nand);

		if (use_naked_nand)
			space.install_readwrite_handler(rio_nnand_base, rio_nnand_base + (rio_nnand_size - 1), read32sm_delegate(*this, FUNC(webtv2_state::naked_nand_r)), write32sm_delegate(*this, FUNC(webtv2_state::naked_nand_w)));
		else
			space.install_readwrite_handler(rio_doc2k_base, rio_doc2k_base + (rio_doc2k_size - 1), read32sm_delegate(*m_mdoc, FUNC(mdoc_collection::read32)), write32sm_delegate(*m_mdoc, FUNC(mdoc_collection::write32)));
	}
}

uint32_t webtv2_state::naked_nand_r(offs_t offset)
{
	return m_naked_nand->data_r();
}

void webtv2_state::naked_nand_w(offs_t offset, uint32_t data)
{
	switch (offset & 0x3)
	{
		case 0x0:
			m_naked_nand->data_w(data & 0xff);
			break;

		case 0x1:
			m_naked_nand->address_w(data & 0xff);
			break;

		case 0x2:
			m_naked_nand->command_w(data & 0xff);
			break;

		default:
			break;
	}
}

//
// SOLO RIO Expasion Bus
//
// Expansion Device 1: 0x04800000-0x04ffffff
// Expansion Device 2: 0x05000000-0x057fffff
// Expansion Device 3: 0x05800000-0x05ffffff
// Expansion Device 4: 0x06000000-0x067fffff
// Expansion Device 5: 0x06800000-0x06ffffff
// Expansion Device 6: 0x07000000-0x077fffff
// Expansion Device 7: 0x07800000-0x07ffffff
//
// The Device ID is found +0x007ffff0 into the expansion device map.
//

void webtv2_state::build_expansion_bus(machine_config &config)
{
	if (has(PEKOE))
		WTV_PEKOEDBG(config, m_pekoe);

	if (has(WEBTV_PORT))
	{
		WTVPORT(config, m_wtvport);
		m_wtvport->set_space(m_maincpu, AS_PROGRAM, WTVPORT_BASE);
		m_wtvport->irq_callback().set_inputline(m_maincpu, MIPS3_IRQ1);
		m_wtvport->diag_callback().set_inputline(m_maincpu, MIPS3_IRQ4);
		m_wtvport->timeout_callback().set(FUNC(webtv2_state::wtvport_timeout));

		auto wtvport_device = [] (device_slot_interface &slot) {
			slot.option_add("printer", WTVPORT_PRINTER);
			slot.option_add("pekoe2", WTVPORT_PEKOE2);
		};

		for (uint32_t slot = 0; slot < WTVPORT_MAX_DEVICES; slot++)
			WTVPORT_SLOT(config, util::string_format("wtvport%u", slot + 1).c_str(), m_wtvport, slot, wtvport_device, nullptr);
	}
}

// Nothing answered a WebTV Port access (empty slot).
void webtv2_state::wtvport_timeout(offs_t offset, uint32_t data)
{
	const bool write = (data != 0);

	m_soloasic->wtvport_timeout(offset, write);

	if (!write)
		m_maincpu->bus_error();
}

//
// SOLO I2C/IIC Bus
//
// There's a few known devices that can sit on this bus:
//
//	Address		Device
//	0x18/0x19	UltimateTV's LSI L64734 tuner 0
//	0x1a/0x1b	UltimateTV's LSI L64734 tuner 1
//	0xa8/0xa9	UltimateTV's Conexant CX24110 tuner 0
//	0xaa/0xab	UltimateTV's Conexant CX24110 tuner 1
//	0x88/0x89	Rockwell/BrookTree Bt827 or Rockwell/BrookTree Bt835 media in/out
//	0x8c/0x8d	Philips SAA7187 video encoder
//				Used for the S-Video and composite out
//	0xa0/0xa1	Atmel AT24C01A EEPROM NVRAM
//				Used for the encryption shared secret (0x14), crash log counter (0x23) and other settings
//	0xb6/0xb7	9850 audio encoder
//	0xc2		ALPS tuner
//	0xd8/0xd9	"Hubby" video decoder in the US-HWD/wtv2hwd box (smells like a Samsung KS0127)
//

void webtv2_state::build_iic_bus(machine_config &config)
{
	if (has(L64734_SAT_TUNER))
	{
		L64734(config, m_l64734_tun0, 0x18);
		L64734(config, m_l64734_tun1, 0x1a);
	}

	if (has(CX24110_SAT_TUNER))
	{
		CX24110(config, m_cx24110_tun0, 0xa8);
		CX24110(config, m_cx24110_tun1, 0xaa);
	}

	if (has(NTSCM_CBL_TUNER | NTSCJ_CBL_TUNER))
		TUNER(config, m_tuner, 0xc2);

	if (has(BT827_MEDIA_IN))
		BT827(config, m_bt827_in, 0x88);

	if (has(BT835_MEDIA_IN))
		BT835(config, m_bt835_in, 0x88);

	if (has(HWD_AVC))
		HWD_HUBBY(config, m_hwd_hubby, 0xd8);

	I2C_24C01(config, m_nvram, 0);
}

uint8_t webtv2_state::iic_sda_r()
{
	int sda_bit = 1;

	auto read_sda = [&sda_bit] (auto &device) {
		sda_bit &= device->sda_read() & 0x1;
	};

	sda_bit &= (m_nvram->read_sda()) & 0x1;

	if (has(NTSCM_CBL_TUNER | NTSCJ_CBL_TUNER))
		read_sda(m_tuner);

	if (has(L64734_SAT_TUNER))
	{
		read_sda(m_l64734_tun0);
		read_sda(m_l64734_tun1);
	}

	if (has(CX24110_SAT_TUNER))
	{
		read_sda(m_cx24110_tun0);
		read_sda(m_cx24110_tun1);
	}

	if (has(BT827_MEDIA_IN))
		read_sda(m_bt827_in);

	if (has(BT835_MEDIA_IN))
		read_sda(m_bt835_in);

	if (has(HWD_AVC))
		read_sda(m_hwd_hubby);

	return sda_bit;
}

void webtv2_state::iic_sda_w(uint8_t sda)
{
	uint8_t scl = m_soloasic->scl_r();

	auto write_bus = [sda, scl] (auto &device) {
		device->sda_write(sda);
		device->scl_write(scl);
	};

	m_nvram->write_sda(sda);
	m_nvram->write_scl(scl);

	if (has(NTSCM_CBL_TUNER | NTSCJ_CBL_TUNER))
		write_bus(m_tuner);

	if (has(L64734_SAT_TUNER))
	{
		write_bus(m_l64734_tun0);
		write_bus(m_l64734_tun1);
	}

	if (has(CX24110_SAT_TUNER))
	{
		write_bus(m_cx24110_tun0);
		write_bus(m_cx24110_tun1);
	}

	if (has(BT827_MEDIA_IN))
		write_bus(m_bt827_in);

	if (has(BT835_MEDIA_IN))
		write_bus(m_bt835_in);

	if (has(HWD_AVC))
		write_bus(m_hwd_hubby);
}


//
// PCI Bus via FUD
//

void webtv2_state::build_pci_bus(machine_config &config)
{
	PCI_ROOT(config, "pci", 0);
	UTV_PCI_HOST(config, m_pcihost, 0, "maincpu");

	FUD_ASIC(config, m_fudasic);

	if (has(HWD_AVC))
		m_fudasic->set_my_shows_gpio_type(fud_asic_device::myshowsled_gpio_type_t::MYSHOWSLED_BIT_DISABLED);
	else if ((m_chip_id & CHIPID_ASIC_MASK) == CHIPID_ASIC_UTVDEV)
		m_fudasic->set_my_shows_gpio_type(fud_asic_device::myshowsled_gpio_type_t::MYSHOWSLED_BIT_ACTIVE_LO);
	else
		m_fudasic->set_my_shows_gpio_type(fud_asic_device::myshowsled_gpio_type_t::MYSHOWSLED_BIT_ACTIVE_HI);

	m_fudasic->ca_card_present_callback().set(m_soloasic, FUNC(solo_asic_device::ca_card_present));

	if (has(USB))
	{
		UTV_OHCI(config, m_usb);
		m_usb->irq_callback().set(m_fudasic, FUNC(fud_asic_device::set_usb_irq));
	}
}

//
// wtvmame FART API
//

void webtv2_state::setup_fartapi(machine_config &config)
{
	if (config.options().wtvnet())
	{
		WTVNET(config, "wtvnet").set_hostcpu(m_maincpu);
	}

	if (config.options().wtvpointer())
	{
		// Mouse clicks on links using a table generated by a pre-patched approm or bootrom. Need to use -wtvpointer to enable
		WTVPOINTER(config, m_pointer);
		m_pointer->set_hostcpu(m_maincpu);
		m_pointer->set_screen("solo:videox:screen");
		m_pointer->set_screen_to_frame(":solo:videox", FUNC(solo_asic_video_device::screen_to_frame));
	}
}

//
// UltimateTV WinCE idle loop speedup
//

uint32_t webtv2_state::utv_read_uint32(offs_t physical) const
{
	const offs_t size = std::min<offs_t>(m_ram_size, m_mainram.bytes());

	return (physical < size && !(physical & 3)) ? m_mainram[physical / 4] : 0;
}

uint8_t webtv2_state::utv_read_uint8(offs_t physical) const
{
	return uint8_t(webtv2_state::utv_read_uint32(physical & ~3) >> ((physical & 3) * 8));
}

void webtv2_state::utv_wait_reset()
{
	m_maincpu->clear_drc_wait_loops();

	m_utv_sched_pc = 0x00000000;
	m_utv_oemidle_pc = 0x00000000;

	m_utv_ata_loop_pc = 0x00000000;

	if (m_utv_wince_scan)
		m_utv_wince_scan->adjust(attotime::from_seconds(1), 0, attotime::from_seconds(1));
}

bool webtv2_state::utv_find_wait_loops()
{
	const offs_t ram_size = std::min<offs_t>(m_ram_size, m_mainram.bytes());

	for (offs_t base = 0; (base + UTV_PAGE_SIZE_BYTES) <= ram_size; base += UTV_PAGE_SIZE_BYTES)
	{
		if (webtv2_state::utv_read_uint32(base + 0x40) != UTV_ROM_SIGNATURE)
			continue;

		const uint32_t romhdr_va = webtv2_state::utv_read_uint32(base + 0x44);
		const offs_t romhdr = romhdr_va & 0x1fffffff;

		if ((romhdr_va & 0xe0000000) != 0x80000000 || webtv2_state::utv_read_uint32(romhdr + 0x08) != (base | 0x80000000))
			continue;

		const uint32_t dll_first = webtv2_state::utv_read_uint32(romhdr + 0x00);
		const uint32_t dll_last = webtv2_state::utv_read_uint32(romhdr + 0x04);

		const uint32_t image_end = webtv2_state::utv_read_uint32(romhdr + 0x0c) & 0x1fffffff;

		const uint32_t module_count = webtv2_state::utv_read_uint32(romhdr + 0x10);

		if (image_end <= base || image_end > ram_size || module_count > 0x400)
			continue;

		// The boot ROM may still be unpacking this image or it may be left over from a warm reset.
		// Only check if we're within the WinCE kernel space.
		const offs_t pc = m_maincpu->pc();
		if (pc >= 0x80000000 && !(pc < 0xa0000000 && (pc & 0x1fffffff) >= base && (pc & 0x1fffffff) < image_end))
			return false;

		struct module_entry {
			offs_t data;
			uint32_t load_addr;
			uint32_t size;
		};
		auto find_module = [&](std::string_view wanted_name, module_entry &found_entry)
		{
			for (uint32_t index = 0; index < module_count; index++)
			{
				const offs_t entry = romhdr + UTV_ROMHDR_TOC_OFFSET + (index * UTV_TOC_ENTRY_SIZE_BYTES);
				const offs_t name = webtv2_state::utv_read_uint32(entry + 0x10) & 0x1fffffff;

				bool match = true;
				for (size_t i = 0; i <= wanted_name.size() && match; i++)
				{
					const char c = char(std::tolower(webtv2_state::utv_read_uint8(name + i)));
					match = (i == wanted_name.size()) ? !c : (c == wanted_name[i]);
				}

				if (!match)
					continue;

				const offs_t e32 = webtv2_state::utv_read_uint32(entry + 0x14) & 0x1fffffff;
				const offs_t o32 = webtv2_state::utv_read_uint32(entry + 0x18) & 0x1fffffff;
				if (!(webtv2_state::utv_read_uint32(e32) & 0xffff) || (webtv2_state::utv_read_uint32(o32 + 0x14) & UTV_O32_COMPRESSED))
					return false;

				found_entry.size = webtv2_state::utv_read_uint32(o32 + 0x08);
				found_entry.data = webtv2_state::utv_read_uint32(o32 + 0x0c) & 0x1fffffff;
				found_entry.load_addr = webtv2_state::utv_read_uint32(o32 + 0x10);

				return (found_entry.data >= base && found_entry.data < image_end && found_entry.size <= (image_end - found_entry.data));
			}

			return false;
		};


		///////
		///////

		module_entry nk;
		if (find_module("nk.exe", nk))
		{
			for (uint32_t offset = 0; offset + sizeof(UTV_SCHEDULER_LOOP) <= nk.size; offset += 4)
			{
				bool match = true;
				for (uint32_t i = 0; i < std::size(UTV_SCHEDULER_LOOP) && match; i++)
				{
					const uint32_t word = webtv2_state::utv_read_uint32(nk.data + offset + (i * 4));

					if (i == UTV_SCHEDULER_LOOP_JAL_IDX || i == UTV_SCHEDULER_LOOP_J_IDX)
						match = ((word & 0xfc000000) == UTV_SCHEDULER_LOOP[i]);
					else
						match = word == UTV_SCHEDULER_LOOP[i];
				}

				if (!match)
					continue;

				const offs_t sched_pc = (nk.data | 0x80000000) + offset;
				const uint32_t jal = webtv2_state::utv_read_uint32(nk.data + offset + (UTV_SCHEDULER_LOOP_JAL_IDX * 4));
				const offs_t oemidle_pc = (sched_pc & 0xf0000000) | ((jal & 0x03ffffff) << 2);

				if (webtv2_state::utv_read_uint32(oemidle_pc & 0x1fffffff) == 0x03e00008 && webtv2_state::utv_read_uint32((oemidle_pc & 0x1fffffff) + 4) == 0x00000000)
				{
					m_utv_sched_pc = sched_pc;
					m_utv_oemidle_pc = oemidle_pc;
				}

				break;
			}
		}

		if (m_utv_oemidle_pc)
		{
			m_maincpu->add_drc_wait_loop(
				m_utv_oemidle_pc,
				0x03e00008,
				[this]()
				{
					return webtv2_state::utv_sched_idle_check();
				}
			);
		}

		///////
		///////

		module_entry atadiskav;
		if (find_module("atadiskav.dll", atadiskav))
		{
			for (uint32_t offset = 0; offset + sizeof(UTV_ATA_BUSY_LOOP) <= atadiskav.size; offset += 4)
			{
				bool match = true;

				for (uint32_t i = 0; i < std::size(UTV_ATA_BUSY_LOOP) && match; i++)
					match = webtv2_state::utv_read_uint32(atadiskav.data + offset + (i * 4)) == UTV_ATA_BUSY_LOOP[i];

				if (!match)
					continue;

				offs_t loop_pc = atadiskav.load_addr + offset;

				if (loop_pc >= UTV_SLOT1_BASE && loop_pc < UTV_SLOT1_BASE * 2)
					loop_pc -= UTV_SLOT1_BASE;

				if (loop_pc >= dll_first && loop_pc < dll_last)
					m_utv_ata_loop_pc = loop_pc;

				break;
			}
		}

		if (m_utv_ata_loop_pc)
		{
			m_maincpu->add_drc_wait_loop(
				m_utv_ata_loop_pc + (UTV_ATA_BUSY_LOOP_WAIT_IDX * 4),
				UTV_ATA_BUSY_LOOP[UTV_ATA_BUSY_LOOP_WAIT_IDX],
				[this]()
				{
					return webtv2_state::utv_ata_bsy_wait_check();
				}
			);
		}

		return true;
	}

	return false;
}

bool webtv2_state::utv_sched_idle_check()
{
	// This is always called when the CPU scheduler is idle so these are just sanity checks to check state, making sure the code underneath is what we expect.

	return (
		uint32_t(m_maincpu->state_int(MIPS3_R31)) == (m_utv_sched_pc + 0x28)
		&& m_mainram[((m_utv_oemidle_pc & 0x1fffffff) / 4) + 1] == 0x00000000
	);
}

bool webtv2_state::utv_ata_bsy_wait_check()
{
	const uint32_t status = m_maincpu->state_int(MIPS3_R15); // the t7 reg from the ATA code

	// status == ATA not busy then keep running code
	if (!(status & 0x80))
		return false;

	// These are sanity checks to make sure the code we hooked onto hasn't changed for whatever reason

	// t7!=t6 which should never happen
	if (status != m_maincpu->state_int(MIPS3_R14))
		return false;

	// Makes sure v0 is the ATA hardware address
	address_space *space;
	offs_t status_reg_addr = uint32_t(m_maincpu->state_int(MIPS3_R2));
	if (!m_maincpu->translate(AS_PROGRAM, device_memory_interface::TR_READ, status_reg_addr, space) || (status_reg_addr & 0x1fffffff) != 0x1e400000)
		return false;

	// Make sure t7 matches the ATA alternate status register
	return (status == uint8_t(m_ata->cs1_r(6)));
}

// On startup we check every second for WinCE's code in RAM.
// Once we find it then we  setup the wait loop hooks and then we no longer need to run utv_wince_scan
TIMER_CALLBACK_MEMBER(webtv2_state::utv_wince_scan)
{
	if (webtv2_state::utv_find_wait_loops())
		m_utv_wince_scan->adjust(attotime::never);
}


////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_lc2(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_R4640_BE,
		CPU_167MHZ,
		MEM_8MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_SOLO1, 1, CHIPID_FAB_TOSHIBA),      // 0x03120000
		SYSCONFIG_LC2_CPU4640_BASE | (7 << SYSCONFIG_BRDREV_SHIFT), // 0x003f8700
		MASKROM | DISK | HWMODEM | NTSCM_CBL_TUNER | BT827_MEDIA_IN | WEBTV_PORT
	);
}

ROM_START(wtv2lc2)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "LC2 BootROM (2.0, build 2046)")
	ROMX_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))
	ROM_SYSTEM_BIOS(1, "joebrom", "Joe Britt's Dev BootROM (12/19/1997)")
	ROMX_LOAD("joebrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(1))

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvhdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_jpp(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_RM5230_BE,
		CPU_167MHZ,
		MEM_16MB,
		MEM_4MB,
		make_chipid(CHIPID_ASIC_SOLO1, 3, CHIPID_FAB_TOSHIBA),                                                       // 0x03320000
		SYSCONFIG_LC2_CPU5230_BASE | SYSCONFIG_BRDTYPE_LC2J | (2 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_VIDNOINVERT, // 0x002fa220
		MASKROM | DISK | HWMODEM | NTSCJ_CBL_TUNER | BT827_MEDIA_IN
	);
}

ROM_START(wtv2jpp)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Japan Plus BootROM (2.0.2, build 3612)")
	ROM_LOAD("bootrom.o", 0x000000, 0x400000, NO_DUMP)

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvjphdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_jpc(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_R4640_BE,
		CPU_167MHZ,
		MEM_8MB,
		MEM_4MB,
		make_chipid(CHIPID_ASIC_SOLO1, 1, CHIPID_FAB_TOSHIBA),      // 0x03120000
		SYSCONFIG_LC2_CPU4640_BASE | (6 << SYSCONFIG_BRDREV_SHIFT), // 0x003f8600
		MASKROM | DISK | HWMODEM | WEBTV_PORT
	);
}

ROM_START(wtv2jpc)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Japan Classic BootROM (2.0J, build 2135)")
	ROM_LOAD("bootrom.o", 0x000000, 0x400000, NO_DUMP)

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvjchdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_derby(machine_config& config)
{
	// chip_id and sys_config courtesy of FairPlay137

	build_webtv_device(
		config,
		MIPS_RM5230_BE,
		CPU_167MHZ,
		MEM_8MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_SOLO1, 3, CHIPID_FAB_TOSHIBA),       // 0x03320000
		SYSCONFIG_LC2_CPU5230_BASE | (10 << SYSCONFIG_BRDREV_SHIFT), // 0x002f8a00
		MASKROM | DISK | SWMODEM | NTSCM_CBL_TUNER | BT827_MEDIA_IN | WEBTV_PORT
	);
}

ROM_START(wtv2drb)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Derby BootROM (2.0.1, build 2243)")
	ROMX_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))
	ROM_SYSTEM_BIOS(1, "dbugrom", "Debug Derby BootROM (2.0.1, build 2243)")
	ROMX_LOAD("dbugrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(1))

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvdhdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

//
// From original flash dump July 4th 2024:
//
// Working Memory Map:
//
//     0xbf400000-0xbf410000: Bootloader/ROM Manager (4kB; U0501+U0502)
//         First few instructions are mapped to the MIPS reset vector @ 0xbfc00000
//         After the MIPS reset vector is called, this section is loaded into memory @ 0x80fe0250 and then jumps to 0x80fe0770 where it tries to load an OS
//
//         0xbfc00000-0xbfc00520: MIPS start code
//             This does initial RAM setup and loads this section into RAM @ 0x80fe0250
//         0xbf400520-0xbf408000: ROM Manager code
//             This is ran from RAM (0x80fe0770-0x80fe8250)
//             This does the initial hardware setup and then boots an OS from flash (either the upgrade or browser OS)
//             There seems to be boot flags @ 0xbf406ea0 (or 0x80fe70f0 in RAM) compiled in. Boot flags usage tbd
//         0xbf408000-0xbf40c000: EraseBlock 0
//             No idea what this is for. Different between MattMan's and Ryders box
//             It's called "EraseBlock 0" in the ROM Manager code and has a 0xa55afff8 header
//         0xbf40c000-0xbf410000: EraseBlock 1
//             No idea what this is for. Different between MattMan's and Ryders box
//             It's called "EraseBlock 1" in the ROM Manager code and has a 0xa55afffc header
//
//     0xbf410000-0xbf420000: Upgrade storage area? (4kB; U0501+U0502)
//         0xbf410000-0xbf414000: Upgrade Sector
//             It's called "Upgrade Sector" in the ROM Manager code and has a 0xae1cffff header. This might be used to store upgrade data during a browser upgrade.
//             The ROM manager uses this logic to boot the browser OS, otherwise the upgrade OS is booted:
//                 ((*0xbf410002) != 0xae1c || (*0xbf410000 & 1) != 0 || (*0xbf410000 & 4) != 0 || (*0xbf410000 & 8) == 0) &&
//                 ((*0xbf410002) != 0xae1c || (*0xbf410000 & 1) != 0 || (*0xbf410000 & 4) != 0 || ((*0xbf410000 & 8) != 0 && (*0xbf410000 & 0x10) == 0))
//
//                 Also, when the box first boots you can press U from the console to star the boot menu. From there you can select the upgrade OS.
//
//     0xbf420000-0xbfa40000: Browser OS Section (6.125MB; U0501+U0502++U0503+U0504)
//         0xbf420000-0xbf9c49b8: nk.bin
//             ROMHdr is @ 0xbf9c388c/0x9f9c388c
//         0xbf9c49b8-0xbfa40000: Padding
//
//     0xbfa40000-0xbfbc0000: Upgrade OS Section (1.5MB; U0503+U0504)
//         0xbfa40000-0xbfb96c74: nk.bin
// `            ROMHdr is @ 0xbfb96884/0x9fb96884
//         0xbfb96c74-0xbfbc0000: Padding
//
//     0xbfbc0000-0xbfbe0000: Modem Firmware Section (128kB; U0503+U0504)
//         0xbfbc0000-0xbfbdf09e: Modem Firmware
//         0xbfbdf09e-0xbfbe0000: Padding
//
//     0xbfbe0000-0xbfc00000: Diagnostic? Section (128kB; U0503+U0504)
//         This is called during the MIPS reset vector stage. This section needs to have 0xb0bfb0bf @ 0xbfbe0000 before it's called.
//
//         0xbfbe0000-0xbfbe0400: Diagnostic? Code
//         0xbfbe0400-0xbfc00000: Padding
//
// This data appears to be mirrored:
//     0x9f400000-0x9fc00000 == 0xbf400000-0xbfc00000
//     0x9fc00000-0xa0000000 == 0xbf400000-0xbf800000
//     0xbfc00000-0xc0000000 == 0xbf400000-0xbf800000
//

void webtv2_state::webtv2_wld(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_RM5230_LE,
		CPU_167MHZ,
		MEM_16MB,
		MEM_4MB,
		make_chipid(CHIPID_ASIC_SOLO1, 1, CHIPID_FAB_TOSHIBA),                                                                                             // 0x03120000
		(SYSCONFIG_LC2_CPU5230_BASE & (~SYSCONFIG_BIG_ENDIAN)) | SYSCONFIG_BRDTYPE_LC2J | (9 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_FLASH | SYSCONFIG_PAL, // 0x0027a90c
		AMD_4MB_FLASH | BANK0_IS_DIAG | HWMODEM | PEKOE
	);
}

ROM_START(wtv2wld)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_newplus(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_RM5230_BE,
		CPU_150MHZ,
		MEM_16MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_SOLO1, 3, CHIPID_FAB_TOSHIBA),                                                 // 0x03320000
		SYSCONFIG_LC2_CPU5230_BASE | (12 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_VIDNOINVERT | SYSCONFIG_FLASH, // 0x002f8c24
		MASKROM | FLASHDISK | SWMODEM | NTSCM_CBL_TUNER | BT827_MEDIA_IN
	);
}

ROM_START(wtv2npl)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "New Plus BootROM (2.0.5, build 2524)")
	ROMX_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))
	ROM_SYSTEM_BIOS(1, "dbugrom", "Debug New Plus BootROM (2.0.5, build 2524)")
	ROMX_LOAD("dbugrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(1))

ROM_END

static INPUT_PORTS_START(flashdisk_defcfg)
	PORT_START("flashdisk_cfg")
	PORT_CONFNAME(0x01, 0x00, "Flash Disk")
	PORT_CONFSETTING(   0x00, "M-Systems DiskOnChip (MD2810-D08)")
	PORT_CONFSETTING(   0x01, "Naked NAND (Toshiba TC58V64)")
INPUT_PORTS_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_newclsc(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_RM5230_BE,
		CPU_150MHZ,
		MEM_8MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_DINKY, 0, CHIPID_FAB_TOSHIBA),                                                                     // 0x05020000
		SYSCONFIG_LC2_CPU5230_BASE | SYSCONFIG_BRDTYPE_BPS | (1 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_FLASH | SYSCONFIG_UNKNOWN1, // 0x002fd106
		MASKROM | FLASHDISK | SWMODEM
	);
}

ROM_START(wtv2ncl)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "New Classic BootROM (2.0.5, build 2524)")
	ROMX_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))
	ROM_SYSTEM_BIOS(1, "dbugrom", "Debug New Classic BootROM (2.0.5, build 2524)")
	ROMX_LOAD("dbugrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(1))

ROM_END


static INPUT_PORTS_START(flashdisk_nndcfg)
	PORT_INCLUDE(flashdisk_defcfg)
	PORT_MODIFY("flashdisk_cfg")
	PORT_CONFNAME(0x01, 0x01, "Flash Disk")
	PORT_CONFSETTING(   0x00, "M-Systems DiskOnChip (MD2810-D08)")
	PORT_CONFSETTING(   0x01, "Naked NAND (Toshiba TC58V64)")
INPUT_PORTS_END



////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_estar(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_RM5230_BE,
		CPU_167MHZ,
		MEM_16MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_SOLO1, 3, CHIPID_FAB_TOSHIBA),                                                          // 0x03320000
		SYSCONFIG_LC2_CPU5230_BASE | SYSCONFIG_BRDTYPE_WEBSTAR | (3 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_CPUENHANCED, // 0x002fc310
		MASKROM | DISK | SWMODEM | ESTAR_SAT_TUNER | BT827_MEDIA_IN,
		AUD_48kHZ
	);
}

ROM_START(wtv2esr)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Echostar BootROM (2.0.3, build 2324)")
	ROM_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP)

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvehdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_utv(machine_config& config)
{
	// This is codenamed "Mercury" and has references to LC3Dtv in the dissasembly.

	build_webtv_device(
		config,
		MIPS_RM5231_BE,
		CPU_250MHZ,
		MEM_32MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_SOLO2, 1, CHIPID_FAB_TOSHIBA),                                                         // 0x04120000
		SYSCONFIG_LC3_CPU5231_BASE | SYSCONFIG_BRDTYPE_LC3DTV | (10 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_SMARTCARD1, // 0x034dea33
		MASKROM | DISK | SWMODEM | L64734_SAT_TUNER | BT835_MEDIA_IN | FUD | USB,
		AUD_48kHZ
	);
}

ROM_START(wtv2utv)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "UltimateTV BootROM (2.0.6, build 2545)")
	ROMX_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))
	ROM_SYSTEM_BIOS(1, "dbugrom", "Debug UltimateTV BootROM (2.0.6, build 2545)")
	ROMX_LOAD("dbugrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(1))
	ROM_SYSTEM_BIOS(2, "dgbprom", "Debug UltimateTV BootROM w/ HD bypass (2.0.6, build 2545)")
	ROMX_LOAD("dgbprom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(2))

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvuhdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_hwd(machine_config& config)
{
	// This is codenamed "Hollywood"

	// Ryder and flamelord pulled a spec sheet for this that has "Thomson", "Philips" and "Possibly Compaq" as manufacturers but no model numbers. Unknown SSID value for Compaq.
	// Spec sheet mentioned "Retail/Service launch - March 2000"
	build_webtv_device(
		config,
		MIPS_RM5231_BE,
		CPU_250MHZ,
		MEM_32MB, // There's also a 16MB variant of this box based on pulled wtv-flashrom files (US-HWD-disk-0MB-16MB-softmodem-CPU5230 + US-HWD-disk-0MB-32MB-softmodem-CPU5230)
		MEM_2MB,
		// 0x04120000 - This is assumed to be the same as wtv2utv. Real chip_id is unknown and needed
		make_chipid(CHIPID_ASIC_SOLO2, 1, CHIPID_FAB_TOSHIBA),
		// 0x032d8233 - This needs a board type 0 on a SOLO2 chip_id to assign US-HWD. Real sysconfig is unknown and needed.
		SYSCONFIG_LC3_CPU5231_BASE | (2 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_SMARTCARD0,
		MASKROM | DISK | SWMODEM | NTSCM_CBL_TUNER | BT835_MEDIA_IN | FUD | USB | HWD_AVC,
		AUD_48kHZ
	);
}

ROM_START(wtv2hwd)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	// Unknown what the bootrom of this box looks like. Using the known UltimateTV retail bootrom as a filler.
	ROM_SYSTEM_BIOS(0, "bootrom", "UltimateTV BootROM (2.0.6, build 2545)")
	ROMX_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvhhdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv2_state::webtv2_utvdev1(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_RM5231_BE,
		CPU_250MHZ,
		MEM_32MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_UTVDEV, 0, CHIPID_FAB_ESILICON),                                                                            // 0x09040000
		SYSCONFIG_LC3_CPU5231_BASE | (2 << SYSCONFIG_BRDREV_SHIFT) | SYSCONFIG_CPUMULT2X | SYSCONFIG_CPUHALFMULT | SYSCONFIG_BRDTYPE_OTHER, // 0x038ff233
		MASKROM | DISK | HWMODEM | CX24110_SAT_TUNER | BT835_MEDIA_IN | FUD | USB,
		AUD_48kHZ
	);
}

ROM_START(wtv2uvd)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "UltimateTV Prototype BootROM (1.1.5, build 26509)")
	ROMX_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))

	DISK_REGION("ata:0:hdd")
	DISK_IMAGE("wtvuhdd", 0x0000, NO_DUMP )

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////



//   YEAR  NAME      PARENT  COMPAT  MACHINE         INPUT             CLASS         INIT       COMPANY    FULLNAME                                                                                 FLAGS
CONS(1997, wtv2lc2,       0,      0, webtv2_lc2,     0,                webtv2_state, base_init, "WebTV",   "WebTV 2: Plus | Sony INT-W200 / Philips MAT972 / Mitsubishi WB-2000 / Samsung SIS-100", 0)
CONS(1997, wtv2jpp,       0,      0, webtv2_jpp,     0,                webtv2_state, base_init, "WebTV",   "WebTV 2: Japan Plus | Sony INT-WJ300 / Panasonic TU-WE100",                             0)
CONS(1997, wtv2jpc,       0,      0, webtv2_jpc,     0,                webtv2_state, base_init, "WebTV",   "WebTV 2: Japan Classic | Sony INT-WJ200 / Fujitsu F993000",                             0)
CONS(1998, wtv2drb,       0,      0, webtv2_derby,   0,                webtv2_state, base_init, "WebTV",   "WebTV 2: Derby | Plus retail models with sneaky changes",                               0)
CONS(1998, wtv2wld,       0,      0, webtv2_wld,     0,                webtv2_state, base_init, "Philips", "WebTV 2: Philips WLD100 Italian Prototype",                                             0)
CONS(1999, wtv2npl,       0,      0, webtv2_newplus, flashdisk_defcfg, webtv2_state, base_init, "WebTV",   "WebTV 2: New Plus | Sony INT-W250 / Philips MAT976 / RCA RW2110",                       0)
CONS(1999, wtv2ncl,       0,      0, webtv2_newclsc, flashdisk_nndcfg, webtv2_state, base_init, "WebTV",   "WebTV 2: BPS | Sony INT-W150 / Philips MAT965 / RCA RW2100",                            0)
CONS(1999, wtv2esr,       0,      0, webtv2_estar,   0,                webtv2_state, base_init, "WebTV",   "WebTV 2: Echostar | DishPlayer 7100 / DishPlayer 7200",                                 0)
CONS(2000, wtv2utv,       0,      0, webtv2_utv,     0,                webtv2_state, base_init, "WebTV",   "WebTV 2: UltimateTV | Sony SAT-W60 / RCA DWD490RE / RCA DWD495RG",                      0)
CONS(2000, wtv2hwd,       0,      0, webtv2_hwd,   0,                  webtv2_state, base_init, "WebTV",   "WebTV 2: UltimateTV Hollywood PVR Box",                                                 0)
CONS(2002, wtv2uvd,       0,      0, webtv2_utvdev1, 0,                webtv2_state, base_init, "WebTV",   "WebTV 2: UltimateTV 2002 Prototype Box",                                                0)
