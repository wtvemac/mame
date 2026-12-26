// license: BSD-3-Clause
// copyright-holders: wtvemac

// Description here

#ifndef MAME_WEBTV_WTVVIDSTREAM_H
#define MAME_WEBTV_WTVVIDSTREAM_H

#pragma once

#include "machine/i2chle.h"

class wtvvidstream_device_base : public device_t, public i2c_hle_interface
{

public:

	wtvvidstream_device_base(const machine_config &mconfig, device_type type, const char *tag, device_t *owner, uint32_t clock, u16 iic_address);

	int sda_read();

protected:

	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

private:

	int m_iic_sda;

	void iic_sda_w(int state);

};

class bt835_decoder_device : public wtvvidstream_device_base
{

public:

	bt835_decoder_device(const machine_config &mconfig, const char *tag, device_t *owner, u16 iic_address, uint32_t clock = 0);

protected:

	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u8 read_data(u16 offset) override;
	virtual void write_data(u16 offset, u8 data) override;

};

DECLARE_DEVICE_TYPE(BT835, bt835_decoder_device)

class bt827_decoder_device : public wtvvidstream_device_base
{

public:

	bt827_decoder_device(const machine_config &mconfig, const char *tag, device_t *owner, u16 iic_address, uint32_t clock = 0);

protected:

	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u8 read_data(u16 offset) override;
	virtual void write_data(u16 offset, u8 data) override;

};

DECLARE_DEVICE_TYPE(BT827, bt827_decoder_device)

// This is used on the US-HWD (Hollywood) PVR boxes and approm names this "Hubby" and interfaces with it using Hubby.dll
// Seems to be based on Samsung KS0127 but may be an unreleased name since the KS0127 datasheet mentions May 2000 (and the planned release of US-HWD is "March 2000").
// The connection to KS0127 comes from the fact the I2C address and registers line up with the Linux driver for KS0127.
class hwd_hubby_device : public wtvvidstream_device_base
{

public:

	static constexpr uint32_t DEC_REGS_SIZE = 0x100;

	hwd_hubby_device(const machine_config &mconfig, const char *tag, device_t *owner, u16 iic_address, uint32_t clock = 0);

protected:

	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u8 read_data(u16 offset) override;
	virtual void write_data(u16 offset, u8 data) override;

private:

	uint8_t m_reg[hwd_hubby_device::DEC_REGS_SIZE];

};

DECLARE_DEVICE_TYPE(HWD_HUBBY, hwd_hubby_device)

class saa71786_encoder_device : public wtvvidstream_device_base
{

public:

	saa71786_encoder_device(const machine_config &mconfig, const char *tag, device_t *owner, u16 iic_address, uint32_t clock = 0);

protected:

	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u8 read_data(u16 offset) override;
	virtual void write_data(u16 offset, u8 data) override;

};

DECLARE_DEVICE_TYPE(SAA71786, saa71786_encoder_device)

class cx25873_encoder_device : public wtvvidstream_device_base
{

public:

	static constexpr uint32_t ENC_ID              = 0x05;
	static constexpr uint32_t ENC_MACROVISION_VER = 0x02;

	static constexpr uint32_t ENC_REGS_SIZE = 0x100;
	static constexpr uint32_t ENC_REG_IDVER = 0x00;

	cx25873_encoder_device(const machine_config &mconfig, const char *tag, device_t *owner, u16 iic_address, uint32_t clock = 0);

protected:

	uint8_t m_reg[cx25873_encoder_device::ENC_REGS_SIZE];

	virtual void device_start() override ATTR_COLD;
	virtual void device_reset() override ATTR_COLD;

	virtual u8 read_data(u16 offset) override;
	virtual void write_data(u16 offset, u8 data) override;

};

DECLARE_DEVICE_TYPE(CX25873, cx25873_encoder_device)

#endif // MAME_WEBTV_WTVVIDSTREAM_H