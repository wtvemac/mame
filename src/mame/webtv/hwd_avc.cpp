// license: BSD-3-Clause
// copyright-holders: wtvemac

// Description here

#include "emu.h"
#include "hwd_avc.h"

DEFINE_DEVICE_TYPE(HWD_MPEGENC, hwd_mpegenc_device, "hwd_mpegenc", "UltimateTV Hollywood MPEG Encoder")

hwd_mpegenc_device::hwd_mpegenc_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock) :
	device_t(mconfig, HWD_MPEGENC, tag, owner, clock)
{
}

void hwd_mpegenc_device::map(address_map &map)
{
	map(0x08, 0x0b).rw(FUNC(hwd_mpegenc_device::reset_r), FUNC(hwd_mpegenc_device::reset_w));
	map(0x0c, 0x0f).rw(FUNC(hwd_mpegenc_device::control_r), FUNC(hwd_mpegenc_device::control_w));

	// ADSP-218x (its "Internal Direct Memory Access")
	map(0x10, 0x13).rw(FUNC(hwd_mpegenc_device::dsp_addr_r), FUNC(hwd_mpegenc_device::dsp_addr_w));
	map(0x14, 0x17).rw(FUNC(hwd_mpegenc_device::dsp_data_r), FUNC(hwd_mpegenc_device::dsp_data_w));

	// Visiontech 'Kfir'
	map(0x18, 0x1b).rw(FUNC(hwd_mpegenc_device::kfir_index_r), FUNC(hwd_mpegenc_device::kfir_index_w));
	map(0x1c, 0x1f).rw(FUNC(hwd_mpegenc_device::kfir_data_r), FUNC(hwd_mpegenc_device::kfir_data_w));
}

void hwd_mpegenc_device::device_start()
{
	m_dsp_pm.fill(0x000000);
	m_dsp_dm.fill(0x0000);

	save_item(NAME(m_reset_cntl));
	save_item(NAME(m_control));

	save_item(NAME(m_dsp_pm));
	save_item(NAME(m_dsp_dm));
	save_item(NAME(m_dsp_addr));
	save_item(NAME(m_dsp_pm_latch));
	save_item(NAME(m_dsp_pm_second));
	save_item(NAME(m_dsp_running));

	save_item(NAME(m_kfir_regs));
	save_item(NAME(m_kfir_index));
	save_item(NAME(m_kfir_ucode_addr));
	save_item(NAME(m_kfir_ucode_hi));
}

void hwd_mpegenc_device::device_reset()
{
	m_reset_cntl = 0x0;
	m_control = 0x0;

	m_dsp_addr = 0x0000;
	m_dsp_pm_latch = 0x0000;
	m_dsp_pm_second = false;
	m_dsp_running = false;

	m_kfir_regs.fill(0x0000);
	m_kfir_ucode.clear();
	m_kfir_index = 0x0000;
	m_kfir_ucode_addr = 0x0000;
	m_kfir_ucode_hi = 0x0000;
}

uint32_t hwd_mpegenc_device::reset_r()
{
	return m_reset_cntl;
}

void hwd_mpegenc_device::reset_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	COMBINE_DATA(&m_reset_cntl);
}

uint32_t hwd_mpegenc_device::control_r()
{
	return m_control;
}

void hwd_mpegenc_device::control_w(offs_t offset, uint32_t data, uint32_t mem_mask)
{
	const uint32_t previous = m_control;

	COMBINE_DATA(&m_control);

	if (m_dsp_running && (~previous & m_control & CONTROL_DSP_STROBE))
		m_dsp_dm[DSP_DM_RESPONSE] = DSP_RESPONSE_OKAY;
}

// ADSP-218x logic

uint32_t hwd_mpegenc_device::dsp_addr_r()
{
	return m_dsp_addr;
}

void hwd_mpegenc_device::dsp_addr_w(uint32_t data)
{
	m_dsp_addr = data;
	m_dsp_pm_second = false;
}

void hwd_mpegenc_device::dsp_addr_next()
{
	m_dsp_addr = (m_dsp_addr & ~DSP_ADDR_MASK) | ((m_dsp_addr + 1) & DSP_ADDR_MASK);
}

uint32_t hwd_mpegenc_device::dsp_data_r()
{
	const uint16_t address = m_dsp_addr & DSP_ADDR_MASK;
	uint16_t data;

	if (m_dsp_addr & DSP_ADDR_IS_DM)
	{
		data = m_dsp_dm[address];

		if (!machine().side_effects_disabled())
			dsp_addr_next();
	}
	else
	{
		// Program words are 24-bits so they take two transfers.
		// The upper 16 bits then the lower 8 bits.
		data = m_dsp_pm_second ? (m_dsp_pm[address] & 0xff) : (m_dsp_pm[address] >> 8);

		if (!machine().side_effects_disabled())
		{
			if (m_dsp_pm_second)
				dsp_addr_next();

			m_dsp_pm_second = !m_dsp_pm_second;
		}
	}

	return data;
}

void hwd_mpegenc_device::dsp_data_w(uint32_t data)
{
	const uint16_t address = m_dsp_addr & DSP_ADDR_MASK;

	if (m_dsp_addr & DSP_ADDR_IS_DM)
	{
		m_dsp_dm[address] = data;

		dsp_addr_next();
	}
	else if (!m_dsp_pm_second)
	{
		m_dsp_pm_latch = data;
		m_dsp_pm_second = true;
	}
	else
	{
		m_dsp_pm[address] = (m_dsp_pm_latch << 8) | (data & 0xff);
		m_dsp_pm_second = false;

		dsp_addr_next();

		if (address == 0x0000)
			m_dsp_running = true;
	}
}

// Visiontech 'Kfir' chip logic

uint8_t hwd_mpegenc_device::kfir_ucode_mode() const
{
	return m_kfir_regs[KFIR_UCODE_CONTROL] & 0xff;
}

bool hwd_mpegenc_device::kfir_ucode_is_data_mode() const
{
	return hwd_mpegenc_device::kfir_ucode_mode() >= KFIR_UCODE_DATA_MODE_START;
}

uint32_t hwd_mpegenc_device::kfir_ucode_key() const
{
	const uint8_t memory = m_kfir_regs[KFIR_UCODE_CONTROL] >> 8;

	const uint8_t bank = (hwd_mpegenc_device::kfir_ucode_mode() - KFIR_UCODE_DATA_MODE_START) / 2;

	return (memory << 24) | (bank << 16) | m_kfir_ucode_addr;
}

uint32_t hwd_mpegenc_device::kfir_index_r()
{
	return m_kfir_index;
}

void hwd_mpegenc_device::kfir_index_w(uint32_t data)
{
	m_kfir_index = data & (KFIR_REG_COUNT - 1);
}

uint32_t hwd_mpegenc_device::kfir_data_r()
{
	switch (m_kfir_index)
	{
		case KFIR_UCODE_DATA_LO:
		{
			if (!hwd_mpegenc_device::kfir_ucode_is_data_mode())
			{
				return m_kfir_ucode_addr;
			}
			else
			{
				const auto word = m_kfir_ucode.find(hwd_mpegenc_device::kfir_ucode_key());
				const uint32_t data = (word != m_kfir_ucode.end()) ? word->second : 0x00000000;

				if (!machine().side_effects_disabled())
				{
					// The firmware reads the low half first then the high half.
					m_kfir_ucode_hi = data >> 16;
					m_kfir_ucode_addr++;
				}

				return data & 0xffff;
			}
		}

		case KFIR_UCODE_DATA_HI:
			return m_kfir_ucode_hi;

		case KFIR_DRAM_TEST_RESULT0:
		case KFIR_DRAM_TEST_RESULT1:
			return 0x0000; // no errors

		case KFIR_FIFO_DATA:
			return 0x0000;

		case KFIR_FIFO_STATUS:
			return KFIR_FIFO_STATUS_EMPTY;

		case KFIR_STATUS:
			return KFIR_STATUS_IDLE;

		default:
			return m_kfir_regs[m_kfir_index];
	}
}

void hwd_mpegenc_device::kfir_data_w(uint32_t data)
{
	m_kfir_regs[m_kfir_index] = data;

	switch (m_kfir_index)
	{
		case KFIR_UCODE_CONTROL:
			m_kfir_ucode_hi = 0x0000;
			break;

		case KFIR_UCODE_DATA_HI:
			m_kfir_ucode_hi = data;
			break;

		case KFIR_UCODE_DATA_LO:
		{
			if (hwd_mpegenc_device::kfir_ucode_is_data_mode())
			{
				m_kfir_ucode[hwd_mpegenc_device::kfir_ucode_key()] = (m_kfir_ucode_hi << 16) | (data & 0xffff);
				m_kfir_ucode_addr++;
			}
			else
			{
				m_kfir_ucode_addr = data;
			}
			break;
		}
	}
}
