// license: BSD-3-Clause
// copyright-holders: wtvemac

// Description here

#ifndef MAME_WEBTV_HWD_AVC_H
#define MAME_WEBTV_HWD_AVC_H

#pragma once

#include <array>
#include <unordered_map>

class hwd_mpegenc_device : public device_t
{

public:

	static constexpr uint32_t DEFAULT_BUS_BASE = 0x1d800000; // RIO device 3
	static constexpr uint32_t DEFAULT_BUS_SIZE = 0x20;

	hwd_mpegenc_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock = 0);

	void map(address_map &map) ATTR_COLD;

protected:

	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:

	static constexpr uint32_t CONTROL_DSP_STROBE = 1 << 12;

	static constexpr uint32_t DSP_MEM_WORDS     = 0x4000;
	static constexpr uint16_t DSP_ADDR_MASK     = DSP_MEM_WORDS - 1;
	static constexpr uint16_t DSP_ADDR_IS_DM    = 1 << 14; // address is in data memory (DSP data) otherwise =0 the address is in program memory (DSP instructions)
	static constexpr uint16_t DSP_DM_COMMAND    = 0x3fd8;
	static constexpr uint16_t DSP_DM_RESPONSE   = 0x3fdc; // host sets this to 0xffff then waits for it to change
	static constexpr uint16_t DSP_RESPONSE_OKAY = 0x0000; // bit 15 is an error

	static constexpr uint32_t KFIR_REG_COUNT = 0x400 >> 2;

	// These are the byte offsets used in MPEGEncoder.dll
	static constexpr uint32_t KFIR_DRAM_TEST_RESULT0 = 0x2ac >> 2;
	static constexpr uint32_t KFIR_DRAM_TEST_RESULT1 = 0x2b0 >> 2;
	static constexpr uint32_t KFIR_UCODE_CONTROL     = 0x320 >> 2;
	static constexpr uint32_t KFIR_UCODE_DATA_LO     = 0x324 >> 2;
	static constexpr uint32_t KFIR_UCODE_DATA_HI     = 0x328 >> 2;
	static constexpr uint32_t KFIR_FIFO_DATA         = 0x32c >> 2;
	static constexpr uint32_t KFIR_FIFO_STATUS       = 0x334 >> 2;
	static constexpr uint32_t KFIR_STATUS            = 0x3f8 >> 2;

	static constexpr uint16_t KFIR_FIFO_STATUS_EMPTY = 1 << 1;
	static constexpr uint16_t KFIR_STATUS_IDLE       = 1;

	// KFIR_UCODE_CONTROL: the high byte selects a microcode memory and the low byte is the mode.
	//
	// The mode changes what KFIR_UCODE_DATA_LO + KFIR_UCODE_DATA_HI does. All guessed from MPEGEncoder.dll:
	//
	//    0, 1     Write sets the address (0 is only used with memory 7. mem 7 seems to do something special)
	//    2        MPEGEncoder.dll does one read and ignores the result (probably to load the address)
	//  Data modes:
	//    3, 5, 7  Write a word to bank 0, 1 or 2 then go to the next address
	//    4, 6, 8  Read a word from bank 0, 1 or 2 then go to the next address
	//
	static constexpr uint8_t KFIR_UCODE_DATA_MODE_START = 3;

	uint32_t reset_r();
	void reset_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U);
	uint32_t control_r();
	void control_w(offs_t offset, uint32_t data, uint32_t mem_mask = ~0U);

	void dsp_addr_next();
	uint32_t dsp_addr_r();
	void dsp_addr_w(uint32_t data);
	uint32_t dsp_data_r();
	void dsp_data_w(uint32_t data);

	uint8_t kfir_ucode_mode() const;
	bool kfir_ucode_is_data_mode() const;
	uint32_t kfir_ucode_key() const;
	uint32_t kfir_index_r();
	void kfir_index_w(uint32_t data);
	uint32_t kfir_data_r();
	void kfir_data_w(uint32_t data);

	uint32_t m_reset_cntl;
	uint32_t m_control;

	std::array<uint32_t, DSP_MEM_WORDS> m_dsp_pm; // 24-bit
	std::array<uint16_t, DSP_MEM_WORDS> m_dsp_dm;
	uint16_t m_dsp_addr;
	uint16_t m_dsp_pm_latch;
	bool m_dsp_pm_second;
	bool m_dsp_running;

	std::array<uint16_t, KFIR_REG_COUNT> m_kfir_regs;
	std::unordered_map<uint32_t, uint32_t> m_kfir_ucode;
	uint16_t m_kfir_index;
	uint16_t m_kfir_ucode_addr;
	uint16_t m_kfir_ucode_hi;

};

DECLARE_DEVICE_TYPE(HWD_MPEGENC, hwd_mpegenc_device)

#endif // MAME_WEBTV_HWD_AVC_H
