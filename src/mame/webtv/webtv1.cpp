// license: BSD-3-Clause
// copyright-holders: FairPlay137, wtvemac

// Description here

#include "emu.h"
#include "emuopts.h"

#include "bus/pc_kbd/keyboards.h"
#include "cpu/mips/mips3.h"
#include "machine/ds2401.h"
#include "machine/intelfsh.h"
#include "spot_asic.h"
#include "wtvdbg.h"
#include "wtvport.h"
#include "wtvport_pekoe2.h"
#include "wtvport_printer.h"
#include "wtvlpthost.h"
#include "wtvlptprinter.h"
#include "bus/centronics/lptsocket.h"
#include "wtvpointer.h"
#include "wtvnet.h"

#include "webtv.lh"

#include "main.h"
#include "screen.h"

#include <bit>

class webtv1_state : public driver_device
{

public:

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
	static constexpr XTAL CPU_250MHZ = XTAL(75'000'000) * 4; // 300MHz for testing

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

	static constexpr uint32_t WTVPORT_BASE        = 0x00800000;
	static constexpr uint32_t WTVPORT_MAX_DEVICES = 3;

	enum device_config_t : uint32_t
	{
		NONE              = 0x00000000,
		FUJITSU_1MB_FLASH = 0x00000001,
		AMD_2MB_FLASH     = 0x00000002,
		AMD_4MB_FLASH     = 0x00000004,
		MX_4MB_FLASH      = 0x00000008,
		FLASHROM          = FUJITSU_1MB_FLASH | AMD_2MB_FLASH | AMD_4MB_FLASH | MX_4MB_FLASH, // any of the flash chips above
		MASKROM           = 0x00000020,
		WEBTV_PORT        = 0x00000800,
		PEKOE             = 0x00200000,
		BANK0_IS_DIAG     = 0x10000000,
		BANK0_IS_BFE      = 0x20000000,
		CUSTOM_ADDRMAP    = 0x80000000
	};

	webtv1_state(const machine_config& mconfig, device_type type, const char* tag) :
		driver_device(mconfig, type, tag),
		m_maincpu(*this, "maincpu"),
		m_mainram(*this, "mainram"), // shared pointer to ram()
		m_spotasic(*this, "spot"),
		m_serial_id(*this, "serial_id"),
		m_nvram(*this, "nvram"),
		m_bank0_flash0(*this, "bank0_flash0"), // labeled U0501, contains upper bits
		m_bank0_flash1(*this, "bank0_flash1"), // labeled U0502, contains lower bits
		m_bank1_flash0(*this, "bank1_flash0"), // labeled U0503, contains upper bits
		m_bank1_flash1(*this, "bank1_flash1"), // labeled U0504, contains lower bits
		m_pekoe(*this, "pekoe"),
		m_wtvport(*this, "wtvport"),
		m_pointer(*this, "pointer")
	{ }

	void base_init();

	void webtv1_bfe(machine_config& config);
	void webtv1_bf0(machine_config& config);
	void webtv1_pal(machine_config& config);
	void webtv1_dev(machine_config& config);
	void webtv1_dev2(machine_config& config);

protected:

	virtual void device_validity_check(validity_checker &valid) const override;
	virtual void device_resolve_objects() override;
	virtual void machine_start() override;
	virtual void machine_reset() override;

private:

	required_device<mips3_device> m_maincpu;
	required_shared_ptr<uint32_t> m_mainram;

	required_device<spot_asic_device> m_spotasic;
	required_device<ds2401_device> m_serial_id;
	required_device<i2cmem_device> m_nvram;

	required_device<intelfsh16_device> m_bank0_flash0;
	required_device<intelfsh16_device> m_bank0_flash1;
	optional_device<intelfsh16_device> m_bank1_flash0;
	optional_device<intelfsh16_device> m_bank1_flash1;

	optional_device<wtvdbg_pekoe_device> m_pekoe;
	optional_device<wtvport_device> m_wtvport;
	optional_device<wtvpointer_device> m_pointer;

	mem_size_t m_ram_size = MEM_8MB;
	mem_size_t m_rom_size = MEM_2MB;
	mem_size_t m_flash_size = MEM_0MB;
	uint32_t m_sys_config = 0x00000000;
	uint32_t m_device_config = WEBTV_PORT;

	uint32_t m_reset_count;

	bool has(uint32_t device_flags) const { return (m_device_config & device_flags) != 0; }

	void build_webtv_device(machine_config &config, cpu_type_t cpu, XTAL cpu_clock, mem_size_t ram_size, mem_size_t rom_size, uint32_t chip_id, uint32_t sys_config, uint32_t device_config);
	void base_addrmap(address_map &map);

	void build_rom_bus(machine_config &config);
	template <typename T> void add_flashrom_array(machine_config &config, const T &type, mem_size_t size);
	void build_flashrom_array(machine_config &config);
	uint32_t bank0_flash_r(offs_t offset);
	void bank0_flash_w(offs_t offset, uint32_t data);
	uint32_t bank1_flash_r(offs_t offset);
	void bank1_flash_w(offs_t offset, uint32_t data);

	void build_expansion_bus(machine_config &config);
	void wtvport_timeout(offs_t offset, uint32_t data);

	void build_iic_bus(machine_config &config);
	uint8_t iic_sda_r();
	void iic_sda_w(uint8_t sda);

	void setup_fartapi(machine_config &config);

};

void webtv1_state::device_validity_check(validity_checker &valid) const
{
	driver_device::device_validity_check(valid);

	if (std::popcount(m_device_config & FLASHROM) > 1)
		osd_printf_error("More than one FLASHROM chip type is set\n");

	if (!has(MASKROM | FLASHROM))
		osd_printf_error("Needs MASKROM or a FLASHROM chip to boot from\n");

	if (has(FLASHROM) && (m_sys_config & SYSCONFIG_ROMTYP0_MASKROM))
		osd_printf_error("There's a FLASHROM chip in bank0 but SYSCONFIG_ROMTYP0_MASKROM is set\n");

	if (has(MASKROM) != ((m_sys_config & SYSCONFIG_ROMTYP1_MASKROM) != 0))
		osd_printf_error("MASKROM (bank1) doesn't match SYSCONFIG_ROMTYP1_MASKROM\n");
}

void webtv1_state::device_resolve_objects()
{
	m_maincpu->mips3drc_set_options(MIPS3DRC_FASTEST_OPTIONS | MIPS3DRC_INVARIANT_FASTRAM);

	uint32_t usable_ram_size = std::min((uint32_t)m_ram_size, MAX_RAM_SIZE);
	m_maincpu->add_fastram(0x00000000, (usable_ram_size - 1), false, m_mainram);
}

void webtv1_state::base_init()
{
	//
}

void webtv1_state::machine_start()
{
	m_reset_count = 0x00000000;

}

void webtv1_state::machine_reset()
{
	m_reset_count++;

	if (m_reset_count == 1)
	{
		if (has(BANK0_IS_BFE))
			popmessage("NOTE: WebTV starts with the display off. Press F3 to power on for pre-alpha builds or F1 to power on for other builds.");
		else
			popmessage("NOTE: WebTV starts with the display off. Press F1 to power on.");
	}
}

void webtv1_state::build_webtv_device(machine_config &config, cpu_type_t cpu, XTAL cpu_clock, mem_size_t ram_size, mem_size_t rom_size, uint32_t chip_id, uint32_t sys_config, uint32_t device_config)
{
	m_ram_size = ram_size;
	m_rom_size = rom_size;
	m_flash_size = MEM_0MB;
	m_sys_config = sys_config;
	m_device_config = device_config;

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

	m_maincpu->set_drc_cache_size(32 * 1024 * 1024);

	if (!has(CUSTOM_ADDRMAP))
		m_maincpu->set_addrmap(AS_PROGRAM, &webtv1_state::base_addrmap);

	XTAL bus_clock = cpu_clock / 2;

	m_maincpu->set_system_clock(bus_clock.value());

	SPOT_ASIC(config, m_spotasic, bus_clock, chip_id, sys_config);
	m_spotasic->set_serial_id(m_serial_id);
	m_spotasic->sda_r_callback().set(FUNC(webtv1_state::iic_sda_r));
	m_spotasic->sda_w_callback().set(FUNC(webtv1_state::iic_sda_w));

	// This connects SPOT's ROM_* lines to different devices
	build_rom_bus(config);

	// This connects SPOT's ROM_EXP_* lines to different devices
	build_expansion_bus(config);

	// This connects SPOT's IIC_CLK and IIC_DATA lines to different devices
	build_iic_bus(config);

	// This is attached to SPOT's one-wire ID_DATA bus.
	DS2401(config, m_serial_id, 0);

	// This allows mouse and ethernet networking support via an in-memory API in MAME
	// Requires a custom approm and isn't really compatible with hardware
	setup_fartapi(config);
}

void webtv1_state::base_addrmap(address_map &map)
{
	map.global_mask(0x1fffffff);

	uint32_t usable_ram_size = std::min((uint32_t)m_ram_size, MAX_RAM_SIZE);
	if (usable_ram_size == MAX_RAM_SIZE)
		map(0x00000000, (usable_ram_size - 1)).ram().share("mainram");
	else
		map(0x00000000, (usable_ram_size - 1)).ram().mirror(MAX_RAM_SIZE - usable_ram_size).share("mainram");

	map(0x04000000, 0x0400ffff).m(m_spotasic, FUNC(spot_asic_device::map));

	if (m_flash_size > 0)
	{
		if (has(BANK0_IS_DIAG))
			map(0x1f400000, 0x1fffffff).rw(FUNC(webtv1_state::bank0_flash_r), FUNC(webtv1_state::bank0_flash_w)).mask(m_flash_size - 1).share("bank0");
		else if (has(BANK0_IS_BFE))
			map(0x1fe00000, 0x1fffffff).rw(FUNC(webtv1_state::bank0_flash_r), FUNC(webtv1_state::bank0_flash_w)).mask(m_flash_size - 1).share("bank0");
		else
			map(0x1f000000, 0x1f4fffff).rw(FUNC(webtv1_state::bank0_flash_r), FUNC(webtv1_state::bank0_flash_w)).mask(m_flash_size - 1).share("bank0");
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
		map(rom_adr_start, rom_adr_end).rw(FUNC(webtv1_state::bank1_flash_r), FUNC(webtv1_state::bank1_flash_w)).share("bank1");
	else
		map(rom_adr_start, 0x1fffffff).rw(FUNC(webtv1_state::bank1_flash_r), FUNC(webtv1_state::bank1_flash_w)).mask(usable_rom_size - 1).share("bank1");

	if (has(PEKOE) && !has(WEBTV_PORT))
	{
		map(0x00f00000, 0x00f0001f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
		map(0x04800000, 0x0480001f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
		map(0x04804000, 0x0480401f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
		map(0x04f00000, 0x04f0001f).m(m_pekoe, FUNC(wtvdbg_pekoe_device::map));
	}
}

//
// WebTV ROM Bus
//
// ROM banks:
//   Bank 0 [ROML]:
//     0x1f000000-0x1f3fffff
//       Typically FLASHROM
//  Diagnostic Space:
//     0x1f400000-0x1f7fffff
//       Extra 4MB space. Named "Diagnostic Space" in Spot_ASIC_Programmer_Model.pdf
//   Bank 1 [ROMU]:
//     0x1f800000-0x1fffffff
//       MASKROM or FLASHROM, CPU reset vector @ 0x1fc00000
//
// Default ROM data levels are strapped on the board and are used to set the SYSCONFIG value
//

void webtv1_state::build_rom_bus(machine_config &config)
{
	build_flashrom_array(config);
}

template <typename T>
void webtv1_state::add_flashrom_array(machine_config &config, const T &type, mem_size_t size)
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

void webtv1_state::build_flashrom_array(machine_config &config)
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

uint32_t webtv1_state::bank0_flash_r(offs_t offset)
{
	//printf("READ: offset=%08x\n", offset);
	uint16_t upper_value = m_bank0_flash0->read(offset);
	uint16_t lower_value = m_bank0_flash1->read(offset);

	if (m_maincpu->get_endianness() == ENDIANNESS_BIG)
		return (upper_value << 0x10) | (lower_value << 0x00);
	else
		return (lower_value << 0x10) | (upper_value << 0x00);
}

void webtv1_state::bank0_flash_w(offs_t offset, uint32_t data)
{
	//printf("WRITE: offset=%08x\n", offset);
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

uint32_t webtv1_state::bank1_flash_r(offs_t offset)
{
	uint16_t upper_value = m_bank1_flash0->read(offset);
	uint16_t lower_value = m_bank1_flash1->read(offset);

	if (m_maincpu->get_endianness() == ENDIANNESS_BIG)
		return (upper_value << 0x10) | (lower_value << 0x00);
	else
		return (lower_value << 0x10) | (upper_value << 0x00);
}

void webtv1_state::bank1_flash_w(offs_t offset, uint32_t data)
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

//
// SPOT ROM Expasion Bus
//
// Expansion Device 1: 0x00800000-0x00ffffff
// Expansion Device 2: 0x01000000-0x017fffff
// Expansion Device 3: 0x01800000-0x01ffffff
// Expansion Device 4: 0x02000000-0x027fffff
// Expansion Device 5: 0x02800000-0x02ffffff
// Expansion Device 6: 0x03000000-0x037fffff
// Expansion Device 7: 0x03800000-0x03ffffff
//
// The Device ID is found +0x007ffff0 into the expansion device map.
//

void webtv1_state::build_expansion_bus(machine_config &config)
{
	if (has(WEBTV_PORT))
	{
		WTVPORT(config, m_wtvport);
		m_wtvport->set_space(m_maincpu, AS_PROGRAM, WTVPORT_BASE);
		m_wtvport->irq_callback().set_inputline(m_maincpu, MIPS3_IRQ1);
		m_wtvport->diag_callback().set_inputline(m_maincpu, MIPS3_IRQ4);
		m_wtvport->timeout_callback().set(FUNC(webtv1_state::wtvport_timeout));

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
		CENTRONICS(config, "pport", pport_device_options, nullptr);

		auto wtvport_device = [] (device_slot_interface &slot) {
			slot.option_add("printer", WTVPORT_PRINTER).machine_config([] (device_t *device) {
				wtvport_printer_device::connect_machine_pport(device, "pport");
			});
			slot.option_add("pekoe2", WTVPORT_PEKOE2);
		};

		const bool has_pekoedbg = has(PEKOE);
		for (uint32_t slot = 0; slot < WTVPORT_MAX_DEVICES; slot++)
		{
			const char *default_card = (has_pekoedbg && slot == 0) ? "pekoe2" : nullptr;
			WTVPORT_SLOT(config, util::string_format("wtvport%u", slot + 1).c_str(), m_wtvport, slot, wtvport_device, default_card);
		}
	}
	else if (has(PEKOE))
	{
		WTV_PEKOEDBG(config, m_pekoe);
	}
}

// Nothing answered a WebTV Port access (empty slot).
void webtv1_state::wtvport_timeout(offs_t offset, uint32_t data)
{
	const bool write = (data != 0);

	m_spotasic->wtvport_timeout(offset, write);

	if (!write)
		m_maincpu->bus_error();
}

//
// SPOT I2C/IIC Bus
//
// There's few known devices that can sit on this bus:
//
//	0x8c/0x8d	Philips SAA7187 video encoder
//				Used for the S-Video and composite out
//	0xa0/0xa1	Atmel AT24C01A EEPROM NVRAM
//				Used for the encryption shared secret (0x14), crash log counter (0x23) and other settings
//

void webtv1_state::build_iic_bus(machine_config &config)
{
	I2C_24C01(config, m_nvram, 0);
}

uint8_t webtv1_state::iic_sda_r()
{
	int sda_bit = 1;

	sda_bit &= (m_nvram->read_sda()) & 0x1;

	return sda_bit;
}

void webtv1_state::iic_sda_w(uint8_t sda)
{
	uint8_t scl = m_spotasic->scl_r();

	m_nvram->write_sda(sda);
	m_nvram->write_scl(scl);
}

//
// wtvmame FART API
//

void webtv1_state::setup_fartapi(machine_config &config)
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
		m_pointer->set_screen("spot:screen");
		m_pointer->set_screen_to_frame(":spot", FUNC(spot_asic_device::screen_to_frame));
	}
}

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv1_state::webtv1_bfe(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_R4640_BE,
		CPU_112MHZ,
		MEM_2MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_FIDO1, 0, CHIPID_FAB_NEC), // 0x01010000 [citation needed]
		SYSCONFIG_BF0_BASE,                                // 0x2becbf8f [citation needed]
		MASKROM | AMD_2MB_FLASH | BANK0_IS_BFE | WEBTV_PORT
	);
}

ROM_START(wtv1bfe)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bfe-boot", "Prototype bfe BootROM (1.0, build 105)")
	ROMX_LOAD("bfe-boot.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(0))
	ROM_SYSTEM_BIOS(1, "prealpha-boot", "Pre-alpha bfe BootROM")
	ROMX_LOAD("prealpha-boot.o", 0x000000, 0x200000, NO_DUMP, ROM_BIOS(1))

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

void webtv1_state::webtv1_bf0(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_R4640_BE,
		CPU_112MHZ,
		MEM_2MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_FIDO1, 0, CHIPID_FAB_NEC), // 0x01010000
		SYSCONFIG_BF0_BASE,                                // 0x2becbf8f
		MASKROM | AMD_2MB_FLASH | WEBTV_PORT
	);
}

ROM_START(wtv1bf0)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Standard bf0 Retail BootROM (1.0, build 105)")
	ROM_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP)

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

// This isn't a know box. It's a pretend box using experimental parameters.

void webtv1_state::webtv1_pal(machine_config& config)
{
	build_webtv_device(
		config,
		MIPS_R4640_BE,
		CPU_112MHZ,
		MEM_4MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_FIDO1, 0, CHIPID_FAB_NEC), // 0x01010000
		SYSCONFIG_BF0_BASE & ~SYSCONFIG_NTSC,              // 0x2becb78f
		MASKROM | MX_4MB_FLASH | WEBTV_PORT
	);
}

ROM_START(wtv1pal)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Standard bf0 Retail BootROM (1.0, build 105)")
	ROM_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP)

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

// This isn't a know box. It's a pretend box using experimental parameters.

void webtv1_state::webtv1_dev(machine_config& config)
{
	// chip=0x03120000, sysconfig=0x3f8700: build 2.0 2046
	build_webtv_device(
		config,
		MIPS_R4640_BE,
		CPU_112MHZ,
		MEM_4MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_FIDO1, 0, CHIPID_FAB_NEC), // 0x01010000
		SYSCONFIG_BF0_BASE,                                // 0x2becbf8f
		MASKROM | MX_4MB_FLASH | WEBTV_PORT | PEKOE
	);
}

ROM_START(wtv1dev)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Standard bf0 Retail BootROM (1.0, build 105)")
	ROM_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP)

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

// This isn't a know box. It's a pretend box using experimental parameters.

void webtv1_state::webtv1_dev2(machine_config& config)
{
	// chip=0x03120000, sysconfig=0x3f8700: build 2.0 2046
	build_webtv_device(
		config,
		MIPS_R4640_BE,
		CPU_112MHZ,
		MEM_2MB,
		MEM_2MB,
		make_chipid(CHIPID_ASIC_FIDO1, 0, CHIPID_FAB_NEC), // 0x01010000
		SYSCONFIG_BF0_BASE,                                // 0x2becbf8f
		MASKROM | AMD_2MB_FLASH | WEBTV_PORT | PEKOE
	);
}

ROM_START(wtv1dv2)

	ROM_REGION(0x8, "serial_id", 0)
	ROM_LOAD("ds2401.bin", 0x0000, 0x0008, NO_DUMP)

	ROM_REGION32_BE(0x800000, "bank1", 0)
	ROM_SYSTEM_BIOS(0, "bootrom", "Standard bf0 Retail BootROM (1.0, build 105)")
	ROM_LOAD("bootrom.o", 0x000000, 0x200000, NO_DUMP)

ROM_END

////////////////////////////////////////////
////////////////////////////////////////////
////////////////////////////////////////////

//   YEAR  NAME      PARENT  COMPAT  MACHINE         INPUT CLASS         INIT       COMPANY  FULLNAME                                  FLAGS
CONS(1996, wtv1bfe,       0,      0, webtv1_bfe,     0,    webtv1_state, base_init, "WebTV", "WebTV 1: bfeapp Protoype Box",           0                 )
CONS(1996, wtv1bf0,       0,      0, webtv1_bf0,     0,    webtv1_state, base_init, "WebTV", "WebTV 1: Classic | MAT960 / INT-W100",   0                 )
CONS(1996, wtv1pal,       0,      0, webtv1_pal,     0,    webtv1_state, base_init, "WebTV", "WebTV 1: PAL Box",                       MACHINE_UNOFFICIAL)
CONS(1996, wtv1dev,       0,      0, webtv1_dev,     0,    webtv1_state, base_init, "WebTV", "WebTV 1: Classic | 4MB Development Box", MACHINE_UNOFFICIAL)
CONS(1996, wtv1dv2,       0,      0, webtv1_dev2,    0,    webtv1_state, base_init, "WebTV", "WebTV 1: Classic | 2MB Development Box", MACHINE_UNOFFICIAL)
