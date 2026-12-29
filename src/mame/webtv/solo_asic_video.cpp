// license: BSD-3-Clause
// copyright-holders: FairPlay137, wtvemac

// Description here

#include "emu.h"
#include "emuopts.h"

#include "screen.h"
#include "solo_asic_video.h"

DEFINE_DEVICE_TYPE(SOLO_ASIC_VIDEO, solo_asic_video_device, "solo_asic_video_device", "WebTV SOLO VIDEO (vid, gfx, dve, div, pot)")

solo_asic_video_device::solo_asic_video_device(const machine_config &mconfig, const char *tag, device_t *owner, uint32_t clock)
	: device_t(mconfig, SOLO_ASIC_VIDEO, tag, owner, clock),
	device_video_interface(mconfig, *this),
	m_hostcpu(*this, finder_base::DUMMY_TAG),
	m_hostram(*this, finder_base::DUMMY_TAG),
	m_screen(*this, "screen"),
	m_vidcap(*this, "vidcap"),
	m_int_enable_cb(*this),
	m_int_irq_cb(*this)
{
}

void solo_asic_video_device::device_start()
{
	// divUnit needs set_raw() to be called for its field timer.
	if (!m_screen->started())
		throw device_missing_dependencies();

	m_div_field_timer = timer_alloc(FUNC(solo_asic_video_device::div_field_end), this);
	m_gfx_writeback_timer = timer_alloc(FUNC(solo_asic_video_device::gfxunit_writeback), this);

	solo_asic_video_device::device_reset();

	save_item(NAME(m_busvid_intenable));
	save_item(NAME(m_busvid_intstat));

	save_item(NAME(m_vid_nstart));
	save_item(NAME(m_vid_nsize));
	save_item(NAME(m_vid_dmacntl));
	save_item(NAME(m_vid_cstart));
	save_item(NAME(m_vid_csize));
	save_item(NAME(m_vid_ccnt));
	save_item(NAME(m_vid_cline));
	save_item(NAME(m_vid_vdata));
	save_item(NAME(m_vid_intenable));
	save_item(NAME(m_vid_intstat));
	save_item(NAME(m_gfx_cntl));
	save_item(NAME(m_gfx_oot_ycount));
	save_item(NAME(m_gfx_ymap_base));
	save_item(NAME(m_gfx_ymap_base_master));
	save_item(NAME(m_gfx_cels_base));
	save_item(NAME(m_gfx_cels_base_master));
	save_item(NAME(m_gfx_initcolor));
	save_item(NAME(m_gfx_ycounter_init));
	save_item(NAME(m_gfx_pausecycles));
	save_item(NAME(m_gfx_oot_cels_base));
	save_item(NAME(m_gfx_oot_ymap_base));
	save_item(NAME(m_gfx_oot_cels_offset));
	save_item(NAME(m_gfx_oot_ymap_count));
	save_item(NAME(m_gfx_termcycle_count));
	save_item(NAME(m_gfx_hcounter_init));
	save_item(NAME(m_gfx_blanklines));
	save_item(NAME(m_gfx_activelines));
	save_item(NAME(m_gfx_wbdstart));
	save_item(NAME(m_gfx_wbdlsize));
	save_item(NAME(m_gfx_wbstride));
	save_item(NAME(m_gfx_wbdconfig));
	save_item(NAME(m_gfx_intenable));
	save_item(NAME(m_gfx_intstat));
	save_item(NAME(m_gfx_codebook));

	save_item(NAME(m_div_synccntl));
	save_item(NAME(m_div_nvbitb));
	save_item(NAME(m_div_nvbilr));
	save_item(NAME(m_div_nvbistart));
	save_item(NAME(m_div_ntb));
	save_item(NAME(m_div_nlr));
	save_item(NAME(m_div_nstart));
	save_item(NAME(m_div_cvbitb));
	save_item(NAME(m_div_cvbilr));
	save_item(NAME(m_div_cvbistart));
	save_item(NAME(m_div_ctb));
	save_item(NAME(m_div_clr));
	save_item(NAME(m_div_cstart));
	save_item(NAME(m_div_syncphase));
	save_item(NAME(m_div_gpio_in));
	save_item(NAME(m_div_gpio_out));
	save_item(NAME(m_div_gpio_in_mask));
	save_item(NAME(m_div_gpio_out_mask));
	save_item(NAME(m_div_dmacntl));
	save_item(NAME(m_div_nextcfg));
	save_item(NAME(m_div_currcfg));
	save_item(NAME(m_div_field));
	save_item(NAME(m_div_irq_pending));

	save_item(NAME(m_dve_unknown1));
	save_item(NAME(m_dve_unknown2));

	save_item(NAME(m_pot_vstart));
	save_item(NAME(m_pot_vsize));
	save_item(NAME(m_pot_blank_color));
	save_item(NAME(m_pot_hstart));
	save_item(NAME(m_pot_hsize));
	save_item(NAME(m_pot_cntl));
	save_item(NAME(m_pot_hintline));
	save_item(NAME(m_pot_intenable));
	save_item(NAME(m_pot_intstat));

	save_item(NAME(m_vid_draw_nstart));
	save_item(NAME(m_pot_draw_hstart));
	save_item(NAME(m_pot_draw_hsize));
	save_item(NAME(m_pot_draw_vstart));
	save_item(NAME(m_pot_draw_vsize));
	save_item(NAME(m_cached_blank_rgb32));
	save_item(NAME(m_pot_draw_hintline));
}

void solo_asic_video_device::device_reset()
{
	m_gfx_frame_valid = false;
	m_vid_frame_valid = false;

	m_busvid_intenable = 0x0;
	m_busvid_intstat = 0x0;

	m_vid_nstart = 0x80000000;
	m_vid_nsize = 0x0;
	m_vid_dmacntl = 0x0;
	m_vid_cstart = 0x0;
	m_vid_csize = 0x0;
	m_vid_ccnt = 0x0;
	m_vid_cline = 0x0;
	m_vid_vdata = 0x0;
	m_vid_intenable = 0x0;
	m_vid_intstat = 0x0;
	m_gfx_cntl = 0x0;
	m_gfx_oot_ycount = 0x0;
	m_gfx_ymap_base = 0x80000000;
	m_gfx_ymap_base_master = 0x80000000;
	m_gfx_cels_base = 0x80000000;
	m_gfx_cels_base_master = 0x80000000;
	m_gfx_initcolor = 0x0;
	m_gfx_ycounter_init = 0x0;
	m_gfx_pausecycles = 0x0;
	m_gfx_oot_cels_base = 0x80000000;
	m_gfx_oot_ymap_base = 0x80000000;
	m_gfx_oot_cels_offset = 0x0;
	m_gfx_oot_ymap_count = 0x0;
	m_gfx_termcycle_count = 0x0;
	m_gfx_hcounter_init = 0x0;
	m_gfx_blanklines = 0x0;
	m_gfx_activelines = 0x0;
	m_gfx_wbdstart = 0x80000000;
	m_gfx_wbdlsize = 0x0;
	m_gfx_wbstride = 0x0;
	m_gfx_wbdconfig = 0x0;
	m_gfx_intenable = 0x0;
	m_gfx_intstat = 0x0;
	m_gfx_codebook.fill(0x0);
	m_gfx_writeback_timer->adjust(attotime::never);

	m_div_synccntl = 0x0;
	m_div_nvbitb = 0x0;
	m_div_nvbilr = 0x0;
	m_div_nvbistart = 0x80000000;
	m_div_ntb = 0x0;
	m_div_nlr = 0x0;
	m_div_nstart = 0x80000000;
	m_div_cvbitb = 0x0;
	m_div_cvbilr = 0x0;
	m_div_cvbistart = 0x80000000;
	m_div_ctb = 0x0;
	m_div_clr = 0x0;
	m_div_cstart = 0x80000000;
	m_div_syncphase = 0x0;
	m_div_gpio_in = 0x0;
	m_div_gpio_out = 0x0;
	m_div_gpio_in_mask = 0x0;
	m_div_gpio_out_mask = (~m_div_gpio_in_mask);
	m_div_dmacntl = 0x0;
	m_div_nextcfg = 0x0;
	m_div_currcfg = 0x0;
	m_div_field = 0;
	m_div_irq_pending = false;

	const attotime field_time = m_screen->frame_period();
	m_div_field_timer->adjust(field_time, 0, field_time);

	m_dve_unknown1 = 0x0;
	m_dve_unknown2 = 0x0;

	m_pot_vstart = POT_DEFAULT_VSTART;
	m_pot_vsize = POT_DEFAULT_VSIZE;
	m_pot_blank_color = POT_DEFAULT_COLOR;
	m_pot_hstart = POT_HSTART_OFFSET + POT_DEFAULT_HSTART;
	m_pot_hsize = POT_DEFAULT_HSIZE;
	m_pot_cntl = 0x0;
	m_pot_hintline = 0x0;
	m_pot_intenable = 0x0;
	m_pot_intstat = 0x0;

	m_vid_draw_nstart = 0x0;
	m_pot_draw_hstart = POT_HSTART_OFFSET;
	m_pot_draw_hsize = m_pot_hsize;
	m_pot_draw_vstart = m_pot_vstart;
	m_pot_draw_vsize = m_pot_vsize;
	m_pot_draw_hintline = 0x0;

	solo_asic_video_device::validate_active_area();
	solo_asic_video_device::cache_blank_rgb32();
}

void solo_asic_video_device::device_stop()
{
	//
}

void solo_asic_video_device::device_add_mconfig(machine_config &config)
{
	VIDEO_CAPTURE(config, m_vidcap);

	SCREEN(config, m_screen);
	m_screen->set_screen_update(FUNC(solo_asic_video_device::screen_update));
	m_screen->screen_vblank().set(FUNC(solo_asic_video_device::vblank_irq));
	if (m_use_pal)
		m_screen->set_raw(PAL_SCREEN_XTAL, PAL_SCREEN_HTOTAL, 0, PAL_SCREEN_HBSTART, PAL_SCREEN_VTOTAL, 0, PAL_SCREEN_VBSTART);
	else
		m_screen->set_raw(NTSC_SCREEN_XTAL, NTSC_SCREEN_HTOTAL, 0, NTSC_SCREEN_HBSTART, NTSC_SCREEN_VTOTAL, 0, NTSC_SCREEN_VBSTART);
}

void solo_asic_video_device::map(address_map &map)
{
	map(0x3000, 0x3fff).m(FUNC(solo_asic_video_device::vid_unit_map));
	map(0x6000, 0x6fff).m(FUNC(solo_asic_video_device::gfx_unit_map));
	map(0x7000, 0x7fff).m(FUNC(solo_asic_video_device::dve_unit_map));
	map(0x8000, 0x8fff).m(FUNC(solo_asic_video_device::div_unit_map));
	map(0x9000, 0x9fff).m(FUNC(solo_asic_video_device::pot_unit_map));
	map(0xd000, 0xdfff).m(FUNC(solo_asic_video_device::mpeg_unit_map));
}

void solo_asic_video_device::vid_unit_map(address_map &map)
{
	map(0x000, 0x003).r(FUNC(solo_asic_video_device::reg_3000_r));                                            // VID_CSTART
	map(0x004, 0x007).r(FUNC(solo_asic_video_device::reg_3004_r));                                            // VID_CSIZE
	map(0x008, 0x00b).r(FUNC(solo_asic_video_device::reg_3008_r));                                            // VID_CCNT
	map(0x00c, 0x00f).rw(FUNC(solo_asic_video_device::reg_300c_r), FUNC(solo_asic_video_device::reg_300c_w)); // VID_NSTART
	map(0x010, 0x013).rw(FUNC(solo_asic_video_device::reg_3010_r), FUNC(solo_asic_video_device::reg_3010_w)); // VID_NSIZE
	map(0x014, 0x017).rw(FUNC(solo_asic_video_device::reg_3014_r), FUNC(solo_asic_video_device::reg_3014_w)); // VID_DMACNTL
	map(0x038, 0x03b).r(FUNC(solo_asic_video_device::reg_3038_r));                                            // VID_INTSTAT
	map(0x138, 0x13b).w(FUNC(solo_asic_video_device::reg_3138_w));                                            // VID_INTSTAT_C
	map(0x03c, 0x03f).rw(FUNC(solo_asic_video_device::reg_303c_r), FUNC(solo_asic_video_device::reg_303c_w)); // VID_INTEN
	map(0x13c, 0x13f).w(FUNC(solo_asic_video_device::reg_313c_w));                                            // VID_INTEN_C
	map(0x040, 0x043).rw(FUNC(solo_asic_video_device::reg_3040_r), FUNC(solo_asic_video_device::reg_3040_w)); // VID_VDATA
}

void solo_asic_video_device::gfx_unit_map(address_map &map)
{
	map(0x004, 0x007).rw(FUNC(solo_asic_video_device::reg_6004_r), FUNC(solo_asic_video_device::reg_6004_w)); // GFX_CONTROL
	map(0x010, 0x013).rw(FUNC(solo_asic_video_device::reg_6010_r), FUNC(solo_asic_video_device::reg_6010_w)); // GFX_OOTYCOUNT
	map(0x014, 0x017).rw(FUNC(solo_asic_video_device::reg_6014_r), FUNC(solo_asic_video_device::reg_6014_w)); // GFX_CELSBASE
	map(0x018, 0x01b).rw(FUNC(solo_asic_video_device::reg_6018_r), FUNC(solo_asic_video_device::reg_6018_w)); // GFX_YMAPBASE
	map(0x01c, 0x01f).rw(FUNC(solo_asic_video_device::reg_601c_r), FUNC(solo_asic_video_device::reg_601c_w)); // GFX_CELSBASEMASTER
	map(0x020, 0x023).rw(FUNC(solo_asic_video_device::reg_6020_r), FUNC(solo_asic_video_device::reg_6020_w)); // GFX_YMAPBASEMASTER
	map(0x024, 0x027).rw(FUNC(solo_asic_video_device::reg_6024_r), FUNC(solo_asic_video_device::reg_6024_w)); // GFX_INITCOLOR
	map(0x028, 0x02b).rw(FUNC(solo_asic_video_device::reg_6028_r), FUNC(solo_asic_video_device::reg_6028_w)); // GFX_YCOUNTERINlT
	map(0x02c, 0x02f).rw(FUNC(solo_asic_video_device::reg_602c_r), FUNC(solo_asic_video_device::reg_602c_w)); // GFX_PAUSECYCLES
	map(0x030, 0x033).rw(FUNC(solo_asic_video_device::reg_6030_r), FUNC(solo_asic_video_device::reg_6030_w)); // GFX_OOTCELSBASE
	map(0x034, 0x037).rw(FUNC(solo_asic_video_device::reg_6034_r), FUNC(solo_asic_video_device::reg_6034_w)); // GFX_OOTYMAPBASE
	map(0x038, 0x03b).rw(FUNC(solo_asic_video_device::reg_6038_r), FUNC(solo_asic_video_device::reg_6038_w)); // GFX_OOTCELSOFFSET
	map(0x03c, 0x03f).rw(FUNC(solo_asic_video_device::reg_603c_r), FUNC(solo_asic_video_device::reg_603c_w)); // GFX_OOTYMAPCOUNT
	map(0x040, 0x043).rw(FUNC(solo_asic_video_device::reg_6040_r), FUNC(solo_asic_video_device::reg_6040_w)); // GFX_TERMCYCLECOUNT
	map(0x044, 0x047).rw(FUNC(solo_asic_video_device::reg_6044_r), FUNC(solo_asic_video_device::reg_6044_w)); // GFX_HCOUNTERINIT
	map(0x048, 0x04b).rw(FUNC(solo_asic_video_device::reg_6048_r), FUNC(solo_asic_video_device::reg_6048_w)); // GFX_BLANKLINES
	map(0x04c, 0x04f).rw(FUNC(solo_asic_video_device::reg_604c_r), FUNC(solo_asic_video_device::reg_604c_w)); // GFX_ACTIVELINES
	map(0x060, 0x063).rw(FUNC(solo_asic_video_device::reg_6060_r), FUNC(solo_asic_video_device::reg_6060_w)); // GFX_INTEN
	map(0x064, 0x067).w(FUNC(solo_asic_video_device::reg_6064_w));                                            // GFX_INTEN_C
	map(0x068, 0x06b).rw(FUNC(solo_asic_video_device::reg_6068_r), FUNC(solo_asic_video_device::reg_6068_w)); // GFX_INTSTAT
	map(0x06c, 0x06f).w(FUNC(solo_asic_video_device::reg_606c_w));                                            // GFX_INTSTAT_C
	map(0x080, 0x083).rw(FUNC(solo_asic_video_device::reg_6080_r), FUNC(solo_asic_video_device::reg_6080_w)); // GFX_WBDSTART
	map(0x084, 0x087).rw(FUNC(solo_asic_video_device::reg_6084_r), FUNC(solo_asic_video_device::reg_6084_w)); // GFX_WBDLSIZE
	map(0x08c, 0x08f).rw(FUNC(solo_asic_video_device::reg_608c_r), FUNC(solo_asic_video_device::reg_608c_w)); // GFX_WBSTRIDE
	map(0x090, 0x093).rw(FUNC(solo_asic_video_device::reg_6090_r), FUNC(solo_asic_video_device::reg_6090_w)); // GFX_WBDCONFIG
	map(0x094, 0x097).rw(FUNC(solo_asic_video_device::reg_6094_r), FUNC(solo_asic_video_device::reg_6094_w)); // GFX_WBDSTART
}

void solo_asic_video_device::dve_unit_map(address_map &map)
{
	map(0x024, 0x027).rw(FUNC(solo_asic_video_device::reg_7024_r), FUNC(solo_asic_video_device::reg_7024_w)); // Unknown1
	map(0x028, 0x02b).rw(FUNC(solo_asic_video_device::reg_7028_r), FUNC(solo_asic_video_device::reg_7028_w)); // Unknown2
}

void solo_asic_video_device::div_unit_map(address_map &map)
{
	map(0x000, 0x003).rw(FUNC(solo_asic_video_device::reg_8000_r), FUNC(solo_asic_video_device::reg_8000_w)); // DIV_SYNCCNTL
	map(0x004, 0x007).rw(FUNC(solo_asic_video_device::reg_8004_r), FUNC(solo_asic_video_device::reg_8004_w)); // DIV_DMACNTL
	map(0x008, 0x00b).rw(FUNC(solo_asic_video_device::reg_8008_r), FUNC(solo_asic_video_device::reg_8008_w)); // DIV_NEXTVBITB
	map(0x00c, 0x00f).rw(FUNC(solo_asic_video_device::reg_800c_r), FUNC(solo_asic_video_device::reg_800c_w)); // DIV_NEXTVBILR
	map(0x010, 0x013).rw(FUNC(solo_asic_video_device::reg_8010_r), FUNC(solo_asic_video_device::reg_8010_w)); // DIV_NEXTVBIADDR
	map(0x014, 0x017).rw(FUNC(solo_asic_video_device::reg_8014_r), FUNC(solo_asic_video_device::reg_8014_w)); // DIV_NEXTTB
	map(0x018, 0x01b).rw(FUNC(solo_asic_video_device::reg_8018_r), FUNC(solo_asic_video_device::reg_8018_w)); // DIV_NEXTLR
	map(0x01c, 0x01f).rw(FUNC(solo_asic_video_device::reg_801c_r), FUNC(solo_asic_video_device::reg_801c_w)); // DIV_NEXTCFG
	map(0x020, 0x023).rw(FUNC(solo_asic_video_device::reg_8020_r), FUNC(solo_asic_video_device::reg_8020_w)); // DIV_NEXTADDR
	map(0x024, 0x027).r(FUNC(solo_asic_video_device::reg_8024_r));                                            // DIV_CURRVBITB
	map(0x028, 0x02b).r(FUNC(solo_asic_video_device::reg_8028_r));                                            // DIV_CURRVBILR
	map(0x02c, 0x02f).r(FUNC(solo_asic_video_device::reg_802c_r));                                            // DIV_CURRVBIADDR
	map(0x030, 0x033).r(FUNC(solo_asic_video_device::reg_8030_r));                                            // DIV_CURRTB
	map(0x034, 0x037).r(FUNC(solo_asic_video_device::reg_8034_r));                                            // DIV_CURRLR
	map(0x038, 0x03b).rw(FUNC(solo_asic_video_device::reg_8038_r), FUNC(solo_asic_video_device::reg_8038_w)); // DIV_CURRCFG
	map(0x03c, 0x03f).r(FUNC(solo_asic_video_device::reg_803c_r));                                            // DlV_CURRADDR
	map(0x060, 0x063).r(FUNC(solo_asic_video_device::reg_8060_r));                                            // DIV_SYNCPHASE
	map(0x064, 0x067).rw(FUNC(solo_asic_video_device::reg_8064_r), FUNC(solo_asic_video_device::reg_8064_w)); // DIV_GPOIOEN
	map(0x068, 0x06b).rw(FUNC(solo_asic_video_device::reg_8068_r), FUNC(solo_asic_video_device::reg_8068_w)); // DIV_GPIOOUT
	map(0x06c, 0x06f).r(FUNC(solo_asic_video_device::reg_806c_r));                                            // DIV_GPIOIN
}

void solo_asic_video_device::pot_unit_map(address_map &map)
{
	map(0x080, 0x083).rw(FUNC(solo_asic_video_device::reg_9080_r), FUNC(solo_asic_video_device::reg_9080_w)); // POT_VSTART
	map(0x084, 0x087).rw(FUNC(solo_asic_video_device::reg_9084_r), FUNC(solo_asic_video_device::reg_9084_w)); // POT_VSIZE
	map(0x088, 0x08b).rw(FUNC(solo_asic_video_device::reg_9088_r), FUNC(solo_asic_video_device::reg_9088_w)); // POT_BLNKCOL
	map(0x08c, 0x08f).rw(FUNC(solo_asic_video_device::reg_908c_r), FUNC(solo_asic_video_device::reg_908c_w)); // POT_HSTART
	map(0x090, 0x093).rw(FUNC(solo_asic_video_device::reg_9090_r), FUNC(solo_asic_video_device::reg_9090_w)); // POT_HSIZE
	map(0x094, 0x097).rw(FUNC(solo_asic_video_device::reg_9094_r), FUNC(solo_asic_video_device::reg_9094_w)); // POT_CNTL
	map(0x098, 0x09b).rw(FUNC(solo_asic_video_device::reg_9098_r), FUNC(solo_asic_video_device::reg_9098_w)); // POT_HINTLINE
	map(0x09c, 0x09f).rw(FUNC(solo_asic_video_device::reg_909c_r), FUNC(solo_asic_video_device::reg_909c_w)); // POT_INTEN
	map(0x0a4, 0x0a7).w(FUNC(solo_asic_video_device::reg_90a4_w));                                            // POT_INTEN_C
	map(0x0a0, 0x0a3).r(FUNC(solo_asic_video_device::reg_90a0_r));                                            // POT_INTSTAT
	map(0x0a8, 0x0ab).rw(FUNC(solo_asic_video_device::reg_90a8_r), FUNC(solo_asic_video_device::reg_90a8_w)); // POT_INTSTAT_C
	map(0x0ac, 0x0af).r(FUNC(solo_asic_video_device::reg_90ac_r));                                            // POT_CLINE
}

void solo_asic_video_device::mpeg_unit_map(address_map &map)
{
	map(0x000, 0x003).r(FUNC(solo_asic_video_device::reg_d000_r));                                            // Unknown Solo2 register. MPEG revision?
}

void solo_asic_video_device::enable_ntsc()
{
	m_use_pal = false;
}

void solo_asic_video_device::enable_pal()
{
	m_use_pal = true;
}

uint32_t solo_asic_video_device::busvid_intenable_get()
{
	return m_busvid_intenable;
}

void solo_asic_video_device::busvid_intenable_set(uint32_t data)
{
	m_busvid_intenable |= data;
	if (m_busvid_intenable != 0x0)
	{
		m_int_enable_cb(1);
	}

	if ((data & BUS_INT_VID_DIVUNIT) && m_div_irq_pending)
	{
		m_div_irq_pending = false;
		solo_asic_video_device::set_video_irq(BUS_INT_VID_DIVUNIT, 0, 1);
	}
}

void solo_asic_video_device::busvid_intenable_clear(uint32_t data)
{
	m_busvid_intenable &= (~data);
}

uint32_t solo_asic_video_device::busvid_intstat_get()
{
	return m_busvid_intstat;
}

void solo_asic_video_device::busvid_intstat_set(uint32_t data)
{
	m_busvid_intstat |= data;
}

void solo_asic_video_device::busvid_intstat_clear(uint32_t data)
{
	uint32_t check_intstat = 0x0;

	switch (data)
	{
		case BUS_INT_VID_GFXUNIT:
			check_intstat = m_gfx_intstat;
			break;

		case BUS_INT_VID_POTUNIT:
			check_intstat = m_pot_intstat;
			break;

		case BUS_INT_VID_VIDUNIT:
			check_intstat = m_vid_intstat;
			break;
	}

	// Windows CE builds
	if (m_hostcpu->get_endianness() == ENDIANNESS_LITTLE)
	{
		solo_asic_video_device::set_video_irq(data, check_intstat, 0);
	}
	// WebTV OS builds
	else if (check_intstat == 0x0)
	{
		m_busvid_intstat &= (~data);

		if(m_busvid_intstat == 0x0)
		{
			m_int_irq_cb(0);
		}
	}
}

void solo_asic_video_device::validate_active_area()
{
	// The active h size can't be larger than the screen width or smaller than 2 pixels.
	m_pot_draw_hsize = std::clamp(m_pot_hsize, (uint32_t)0x2, (uint32_t)m_screen->width());
	// The active v size can't be larger than the screen height or smaller than 2 pixels.
	m_pot_draw_vsize = std::clamp(m_pot_vsize, (uint32_t)0x2, (uint32_t)m_screen->height());

	m_vid_draw_nstart = m_vid_nstart;

	uint32_t hstart_offset = POT_HSTART_OFFSET;
	uint32_t vstart_offset = POT_VSTART_OFFSET;
	if (m_pot_cntl & POT_FCNTL_USEGFX)
	{
		m_pot_draw_hsize = std::min(m_pot_draw_hsize, 2 * m_gfx_hcounter_init);
		m_pot_draw_vsize = std::min(m_pot_draw_vsize, (2 * m_gfx_activelines) - m_gfx_blanklines - 2);
	}
	else
	{
		uint32_t line_scale = solo_asic_video_device::vid_line_scale();

		m_pot_draw_vsize = std::clamp(m_pot_vsize * line_scale, (uint32_t)0x2, (uint32_t)m_screen->height());

		m_vid_draw_nstart += (2 / line_scale) * (m_pot_draw_hsize * BYTES_PER_PIXEL);
		m_pot_draw_vsize = m_pot_draw_vsize - 2;
	}

	// The active h start can't be smaller than 2
	m_pot_draw_hstart = std::max((int32_t)m_pot_hstart - (int32_t)hstart_offset, (int32_t)0x2);
	// The active v start can't be smaller than 2
	m_pot_draw_vstart = std::max((int32_t)m_pot_vstart - (int32_t)vstart_offset, (int32_t)0x2);

	// The active h start can't push the active area off the screen.
	if ((m_pot_draw_hstart + m_pot_draw_hsize) > m_screen->width())
		m_pot_draw_hstart = (m_screen->width() - m_pot_draw_hsize); // to screen edge
	else if ((int32_t)m_pot_draw_hstart < 0)
		m_pot_draw_hstart = 0;

	// The active v start can't push the active area off the screen.
	if ((m_pot_draw_vstart + m_pot_draw_vsize) > m_screen->height())
		m_pot_draw_vstart = (m_screen->height() - m_pot_draw_vsize); // to screen edge
	else if ((int32_t)m_pot_draw_vstart < 0)
		m_pot_draw_vstart = 0;
}

bool solo_asic_video_device::screen_to_frame(int32_t screen_x, int32_t screen_y, int32_t &frame_x, int32_t &frame_y, const rectangle &guest_viewport) const
{
	// Maps a screen pixel to the pixel of the active area. false if outside the active area.

	if (screen_x < (int32_t)m_pot_draw_hstart || screen_x >= (int32_t)(m_pot_draw_hstart + m_pot_draw_hsize))
		return false;
	else if (screen_y < (int32_t)m_pot_draw_vstart || screen_y >= (int32_t)(m_pot_draw_vstart + m_pot_draw_vsize))
		return false;


	frame_x = screen_x - m_pot_draw_hstart;
	frame_y = screen_y - m_pot_draw_vstart;

	if ((m_pot_cntl & POT_FCNTL_USEGFX) && !guest_viewport.empty())
	{
		frame_x -= int32_t(m_pot_draw_hsize / 2) - guest_viewport.width() / 2 + guest_viewport.left();
		frame_y -= int32_t(m_pot_draw_vsize / 2) - guest_viewport.height() / 2 + guest_viewport.top();
	}
	if (!(m_pot_cntl & POT_FCNTL_USEGFX) && m_pot_draw_hsize != 0)
	{
		frame_y /= (int32_t)solo_asic_video_device::vid_line_scale();
		frame_y += (m_vid_draw_nstart - m_vid_nstart) / (m_pot_draw_hsize * BYTES_PER_PIXEL);
	}

	return true;
}

void solo_asic_video_device::vblank_irq(int state)
{
	solo_asic_video_device::set_video_irq(BUS_INT_VID_POTUNIT, POT_INT_VSYNCO, 1);
}

uint32_t solo_asic_video_device::reg_3000_r()
{
	return m_vid_cstart;
}

uint32_t solo_asic_video_device::reg_3004_r()
{
	return m_vid_csize;
}

uint32_t solo_asic_video_device::reg_3008_r()
{
	return m_vid_ccnt;
}

uint32_t solo_asic_video_device::reg_300c_r()
{
	return m_vid_nstart;
}

void solo_asic_video_device::reg_300c_w(uint32_t data)
{
	data &= (~0xfc000003);

	bool has_changed = (m_vid_nstart != data);

	m_vid_nstart = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_3010_r()
{
	return m_vid_nsize;
}

void solo_asic_video_device::reg_3010_w(uint32_t data)
{
	bool has_changed = (m_vid_nsize != data);

	m_vid_nsize = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_3014_r()
{
	return m_vid_dmacntl;
}

void solo_asic_video_device::reg_3014_w(uint32_t data)
{
	if ((m_vid_dmacntl ^ data) & VID_DMACNTL_NV && data & VID_DMACNTL_NV)
		solo_asic_video_device::validate_active_area();

	m_vid_dmacntl = data;
}

uint32_t solo_asic_video_device::reg_3038_r()
{
	return m_vid_intstat;
}

void solo_asic_video_device::reg_3138_w(uint32_t data)
{
	solo_asic_video_device::set_video_irq(BUS_INT_VID_VIDUNIT, data, 0);
}

uint32_t solo_asic_video_device::reg_303c_r()
{
	return m_vid_intenable;
}

void solo_asic_video_device::reg_303c_w(uint32_t data)
{
	m_vid_intenable |= data;
	if (m_vid_intenable != 0x0)
	{
		m_busvid_intenable |= BUS_INT_VID_VIDUNIT;
		m_int_enable_cb(1);
	}
}

void solo_asic_video_device::reg_313c_w(uint32_t data)
{
	solo_asic_video_device::reg_3138_w(data);
	m_vid_intenable &= (~data);
}

uint32_t solo_asic_video_device::reg_3040_r()
{
	return m_vid_vdata;
}

void solo_asic_video_device::reg_3040_w(uint32_t data)
{
	m_vid_vdata = data;
}

uint32_t solo_asic_video_device::reg_6004_r()
{
	return m_gfx_cntl;
}

void solo_asic_video_device::reg_6004_w(uint32_t data)
{
	m_gfx_cntl = data;

	solo_asic_video_device::gfxunit_writeback_schedule();
}

uint32_t solo_asic_video_device::reg_6010_r()
{
	return m_gfx_oot_ycount;
}

void solo_asic_video_device::reg_6010_w(uint32_t data)
{
	m_gfx_oot_ycount = data;
}

uint32_t solo_asic_video_device::reg_6014_r()
{
	return m_gfx_cels_base;
}

void solo_asic_video_device::reg_6014_w(uint32_t data)
{
	m_gfx_cels_base = data & (~0xfc000003);
}

uint32_t solo_asic_video_device::reg_6018_r()
{
	return m_gfx_ymap_base;
}

void solo_asic_video_device::reg_6018_w(uint32_t data)
{
	m_gfx_ymap_base = data & (~0xfc000003);
}

uint32_t solo_asic_video_device::reg_601c_r()
{
	return m_gfx_cels_base_master;
}

void solo_asic_video_device::reg_601c_w(uint32_t data)
{
	m_gfx_cels_base_master = data & (~0xfc000003);
}

uint32_t solo_asic_video_device::reg_6020_r()
{
	return m_gfx_ymap_base_master;
}

void solo_asic_video_device::reg_6020_w(uint32_t data)
{
	m_gfx_ymap_base_master = data & (~0xfc000003);
}

uint32_t solo_asic_video_device::reg_6024_r()
{
	return m_gfx_initcolor;
}

void solo_asic_video_device::reg_6024_w(uint32_t data)
{
	m_gfx_initcolor = data;
}

uint32_t solo_asic_video_device::reg_6028_r()
{
	return m_gfx_ycounter_init;
}

void solo_asic_video_device::reg_6028_w(uint32_t data)
{
	m_gfx_ycounter_init = data;
}

uint32_t solo_asic_video_device::reg_602c_r()
{
	return m_gfx_pausecycles;
}

void solo_asic_video_device::reg_602c_w(uint32_t data)
{
	m_gfx_pausecycles = data;
}

uint32_t solo_asic_video_device::reg_6030_r()
{
	return m_gfx_oot_cels_base;
}

void solo_asic_video_device::reg_6030_w(uint32_t data)
{
	m_gfx_oot_cels_base = data;
}

uint32_t solo_asic_video_device::reg_6034_r()
{
	return m_gfx_oot_ymap_base;
}

void solo_asic_video_device::reg_6034_w(uint32_t data)
{
	m_gfx_oot_ymap_base = data;
}

uint32_t solo_asic_video_device::reg_6038_r()
{
	return m_gfx_oot_cels_offset;
}

void solo_asic_video_device::reg_6038_w(uint32_t data)
{
	m_gfx_oot_cels_offset = data;
}

uint32_t solo_asic_video_device::reg_603c_r()
{
	return m_gfx_oot_ymap_count;
}

void solo_asic_video_device::reg_603c_w(uint32_t data)
{
	m_gfx_oot_ymap_count = data;
}

uint32_t solo_asic_video_device::reg_6040_r()
{
	return m_gfx_termcycle_count;
}

void solo_asic_video_device::reg_6040_w(uint32_t data)
{
	m_gfx_termcycle_count = data;
}

uint32_t solo_asic_video_device::reg_6044_r()
{
	return m_gfx_hcounter_init;
}

void solo_asic_video_device::reg_6044_w(uint32_t data)
{
	m_gfx_hcounter_init = data;
}

uint32_t solo_asic_video_device::reg_6048_r()
{
	return m_gfx_blanklines;
}

void solo_asic_video_device::reg_6048_w(uint32_t data)
{
	bool has_changed = (m_gfx_blanklines != data);

	m_gfx_blanklines = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_604c_r()
{
	return m_gfx_activelines;
}

void solo_asic_video_device::reg_604c_w(uint32_t data)
{
	bool has_changed = (m_gfx_activelines != data);

	m_gfx_activelines = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_6060_r()
{
	return m_gfx_intenable;
}

void solo_asic_video_device::reg_6060_w(uint32_t data)
{
	m_gfx_intenable |= data;
	if (m_gfx_intenable != 0x0)
	{
		m_busvid_intenable |= BUS_INT_VID_GFXUNIT;
		m_int_enable_cb(1);
	}
}

void solo_asic_video_device::reg_6064_w(uint32_t data)
{
	solo_asic_video_device::reg_606c_w(data);
	m_gfx_intenable &= (~data);
}

uint32_t solo_asic_video_device::reg_6068_r()
{
	return m_gfx_intstat;
}

void solo_asic_video_device::reg_6068_w(uint32_t data)
{
	m_gfx_intstat |= data;
}

void solo_asic_video_device::reg_606c_w(uint32_t data)
{
	solo_asic_video_device::set_video_irq(BUS_INT_VID_GFXUNIT, data, 0);
}

uint32_t solo_asic_video_device::reg_6080_r()
{
	return m_gfx_wbdstart;
}

void solo_asic_video_device::reg_6080_w(uint32_t data)
{
	m_gfx_wbdstart = data & (~0xfc000003);
}
uint32_t solo_asic_video_device::reg_6084_r()
{
	return m_gfx_wbdlsize;
}

void solo_asic_video_device::reg_6084_w(uint32_t data)
{
	m_gfx_wbdlsize = data;
}

uint32_t solo_asic_video_device::reg_608c_r()
{
	return m_gfx_wbstride;
}

void solo_asic_video_device::reg_608c_w(uint32_t data)
{
	m_gfx_wbstride = data;
}

uint32_t solo_asic_video_device::reg_6090_r()
{
	return m_gfx_wbdconfig;
}

void solo_asic_video_device::reg_6090_w(uint32_t data)
{
	m_gfx_wbdconfig = data;

	solo_asic_video_device::gfxunit_writeback_schedule();
}

uint32_t solo_asic_video_device::reg_6094_r()
{
	return m_gfx_wbdstart;
}

void solo_asic_video_device::reg_6094_w(uint32_t data)
{
	m_gfx_wbdstart = data;
}

// dveUnit registers

uint32_t solo_asic_video_device::reg_7024_r()
{
	return m_dve_unknown1;
}

void solo_asic_video_device::reg_7024_w(uint32_t data)
{
	m_dve_unknown1 = data;
}

uint32_t solo_asic_video_device::reg_7028_r()
{
	return m_dve_unknown2;
}

void solo_asic_video_device::reg_7028_w(uint32_t data)
{
	m_dve_unknown2 = data;
}

// divUnit registers

uint32_t solo_asic_video_device::reg_8000_r()
{
	return m_div_synccntl;
}

void solo_asic_video_device::reg_8000_w(uint32_t data)
{
	m_div_synccntl = data;
}

uint32_t solo_asic_video_device::reg_8004_r()
{
	return m_div_dmacntl;
}

void solo_asic_video_device::reg_8004_w(uint32_t data)
{
	m_div_dmacntl = data;

	if (data & DIV_DMACNTL_RESET)
	{
		m_div_currcfg &= (~DIV_CFG_ENABLES);
		m_div_irq_pending = false;
	}
	else
	{
		solo_asic_video_device::div_load_curr();
	}
}

uint32_t solo_asic_video_device::reg_8008_r()
{
	return m_div_nvbitb;
}

void solo_asic_video_device::reg_8008_w(uint32_t data)
{
	m_div_nvbitb = data;
}
uint32_t solo_asic_video_device::reg_800c_r()
{
	return m_div_nvbilr;
}

void solo_asic_video_device::reg_800c_w(uint32_t data)
{
	m_div_nvbilr = data;
}

uint32_t solo_asic_video_device::reg_8010_r()
{
	return m_div_nvbistart;
}

void solo_asic_video_device::reg_8010_w(uint32_t data)
{
	m_div_nvbistart = data;
}

uint32_t solo_asic_video_device::reg_8014_r()
{
	return m_div_ntb;
}

void solo_asic_video_device::reg_8014_w(uint32_t data)
{
	m_div_ntb = data;
}

uint32_t solo_asic_video_device::reg_8018_r()
{
	return m_div_nlr;
}

void solo_asic_video_device::reg_8018_w(uint32_t data)
{
	m_div_nlr = data;
}

uint32_t solo_asic_video_device::reg_801c_r()
{
	return m_div_nextcfg;
}

void solo_asic_video_device::reg_801c_w(uint32_t data)
{
	m_div_nextcfg = data;
}

uint32_t solo_asic_video_device::reg_8020_r()
{
	return m_div_nstart;
}

void solo_asic_video_device::reg_8020_w(uint32_t data)
{
	m_div_nstart = data;
}

uint32_t solo_asic_video_device::reg_8024_r()
{
	return m_div_cvbitb;
}

uint32_t solo_asic_video_device::reg_8028_r()
{
	return m_div_cvbilr;
}

uint32_t solo_asic_video_device::reg_802c_r()
{
	return m_div_cvbistart;
}

uint32_t solo_asic_video_device::reg_8030_r()
{
	return m_div_ctb;
}

uint32_t solo_asic_video_device::reg_8034_r()
{
	return m_div_clr;
}

uint32_t solo_asic_video_device::reg_8038_r()
{
	return m_div_currcfg;
}

// The WebTV OS sets the enable bits here on start and needs them to read back, and clears them on shutdown.
void solo_asic_video_device::reg_8038_w(uint32_t data)
{
	m_div_currcfg = data;
}

uint32_t solo_asic_video_device::reg_803c_r()
{
	return m_div_cstart;
}

uint32_t solo_asic_video_device::reg_8060_r()
{
	return m_div_syncphase;
}

uint32_t solo_asic_video_device::reg_8064_r()
{
	return m_div_gpio_out_mask;
}

void solo_asic_video_device::reg_8064_w(uint32_t data)
{
	m_div_gpio_out_mask = data;
	m_div_gpio_in_mask = (~m_div_gpio_out_mask);
}

uint32_t solo_asic_video_device::reg_8068_r()
{
	return (m_div_gpio_out & m_div_gpio_out_mask);
}

void solo_asic_video_device::reg_8068_w(uint32_t data)
{
	data &= m_div_gpio_out_mask;

	m_div_gpio_out |= data;
}

uint32_t solo_asic_video_device::reg_806c_r()
{
	return (m_div_gpio_in & m_div_gpio_in_mask);
}

void solo_asic_video_device::div_load_curr()
{
	if (m_div_currcfg & DIV_CFG_ENABLES)
		return;

	if (!(m_div_dmacntl & DIV_DMACNTL_DMAEN) || !(m_div_dmacntl & (DIV_DMACNTL_NV | DIV_DMACNTL_NVF)))
		return;

	if (m_div_dmacntl & DIV_DMACNTL_PINGPONG)
	{
		std::swap(m_div_cvbitb, m_div_nvbitb);
		std::swap(m_div_cvbilr, m_div_nvbilr);
		std::swap(m_div_cvbistart, m_div_nvbistart);
		std::swap(m_div_ctb, m_div_ntb);
		std::swap(m_div_clr, m_div_nlr);
		std::swap(m_div_cstart, m_div_nstart);
		std::swap(m_div_currcfg, m_div_nextcfg);
	}
	else
	{
		m_div_cvbitb = m_div_nvbitb;
		m_div_cvbilr = m_div_nvbilr;
		m_div_cvbistart = m_div_nvbistart;
		m_div_ctb = m_div_ntb;
		m_div_clr = m_div_nlr;
		m_div_cstart = m_div_nstart;
		m_div_currcfg = m_div_nextcfg;
	}
}

void solo_asic_video_device::div_capture_field()
{
	// video DMA for one field using divUnit's scaling parameters

	const uint32_t first_line = (m_div_ctb >> 16) & DIV_TB_LINE_MASK;
	const uint32_t last_line = m_div_ctb & DIV_TB_LINE_MASK;

	if (last_line >= first_line)
	{
		const uint32_t width = (m_div_clr & DIV_LR_WIDTH_MASK) << 4;
		const uint32_t lines = last_line - first_line + 1;
		const uint32_t stride = m_div_currcfg & DIV_CFG_STRIDE;

		m_vidcap->copy_field(m_div_field, width, lines, stride, m_div_cstart & DIV_ADDR_MASK, &m_hostram[0], m_hostram.length());
	}
}

TIMER_CALLBACK_MEMBER(solo_asic_video_device::div_field_end)
{
	// Latch once per frame so both fields come from the same host frame. Latching per field could mix two host frames and leave jagged edges on anything moving.
	if (m_div_field == 0 && (m_div_currcfg & DIV_CFG_VIDEO_EN))
		m_vidcap->latch_frame();

	bool field_matches = (((m_div_currcfg & DIV_CFG_FIELD) != 0) == (m_div_field != 0));

	if ((m_div_currcfg & DIV_CFG_ENABLES) && field_matches)
	{
		// Nothing is written for VBI. The WebTV OS only needs the interrupt.
		if (m_div_currcfg & DIV_CFG_VIDEO_EN)
			solo_asic_video_device::div_capture_field();

		m_div_currcfg &= (~DIV_CFG_ENABLES);
		solo_asic_video_device::div_load_curr();

		if (m_busvid_intenable & BUS_INT_VID_DIVUNIT)
			solo_asic_video_device::set_video_irq(BUS_INT_VID_DIVUNIT, 0, 1);
		else
			m_div_irq_pending = true;
	}

	m_div_field ^= 1;
}

// potUnit registers

uint32_t solo_asic_video_device::reg_9080_r()
{
	return m_pot_vstart;
}

void solo_asic_video_device::reg_9080_w(uint32_t data)
{
	bool has_changed = (m_pot_vstart != data);

	m_pot_vstart = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_9084_r()
{
	return m_pot_vsize;
}

void solo_asic_video_device::reg_9084_w(uint32_t data)
{
	bool has_changed = (m_pot_vstart != data);

	m_pot_vsize = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_9088_r()
{
	return m_pot_blank_color;
}

void solo_asic_video_device::reg_9088_w(uint32_t data)
{
	m_pot_blank_color = data;

	solo_asic_video_device::cache_blank_rgb32();
}

uint32_t solo_asic_video_device::reg_908c_r()
{
	return m_pot_hstart;
}

void solo_asic_video_device::reg_908c_w(uint32_t data)
{
	bool has_changed = (m_pot_hstart != data);

	m_pot_hstart = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_9090_r()
{
	return m_pot_hsize;
}

void solo_asic_video_device::reg_9090_w(uint32_t data)
{
	bool has_changed = (m_pot_hsize != data);

	m_pot_hsize = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_9094_r()
{
	return m_pot_cntl;
}

void solo_asic_video_device::reg_9094_w(uint32_t data)
{
	bool has_changed = (((m_pot_cntl ^ data) & POT_FCNTL_USEGFX && data & POT_FCNTL_USEGFX) || ((m_pot_cntl ^ data) & POT_FCNTL_PROGRESSIVE));

	m_pot_cntl = data;

	if (has_changed)
		solo_asic_video_device::validate_active_area();
}

uint32_t solo_asic_video_device::reg_9098_r()
{
	return m_pot_hintline;
}

void solo_asic_video_device::reg_9098_w(uint32_t data)
{
	m_pot_hintline = data;

	m_pot_draw_hintline = std::min(m_pot_hintline, (uint32_t)(m_screen->height() - 1));
}

// _vid_ int variables are being used because everything fires as Vvid interrupts right now (code was copied from SPOT)

uint32_t solo_asic_video_device::reg_909c_r()
{
	return m_pot_intenable;
}

void solo_asic_video_device::reg_909c_w(uint32_t data)
{
	m_pot_intenable |= data;
	if (m_pot_intenable != 0x0)
	{
		m_busvid_intenable |= BUS_INT_VID_POTUNIT;
		m_int_enable_cb(1);
	}
}

void solo_asic_video_device::reg_90a4_w(uint32_t data)
{
	solo_asic_video_device::reg_90a8_w(data);
	m_pot_intenable &= (~data);
}

uint32_t solo_asic_video_device::reg_90a0_r()
{
	return m_pot_intstat;
}

uint32_t solo_asic_video_device::reg_90a8_r()
{
	return m_pot_intstat;
}

void solo_asic_video_device::reg_90a8_w(uint32_t data)
{
	solo_asic_video_device::set_video_irq(BUS_INT_VID_POTUNIT, data, 0);
}

uint32_t solo_asic_video_device::reg_90ac_r()
{
	return m_screen->vpos();
}

// mpegUnit registers

uint32_t solo_asic_video_device::reg_d000_r()
{
	return 0x00020000;
}

void solo_asic_video_device::set_video_irq(uint32_t mask, uint32_t sub_mask, int state)
{
	if (m_busvid_intenable & mask)
	{
		uint32_t sub_intstat = 0x00;

		switch (mask)
		{
			case BUS_INT_VID_DIVUNIT:
				// The divUnit has no interrupt status bits, it's only the bus bit.
				break;

			case BUS_INT_VID_GFXUNIT:
				if (state)
				{
					sub_mask &= m_gfx_intenable;
					m_gfx_intstat |= sub_mask;
					state = (sub_mask != 0);
				}
				else
				{
					// Always allow clearing, even if the source was disabled after it was raised.
					m_gfx_intstat &= (~sub_mask);
				}
				sub_intstat = m_gfx_intstat;
				break;

			case BUS_INT_VID_POTUNIT:
				if (m_pot_intenable & sub_mask)
				{
					if (state)
						m_pot_intstat |= sub_mask;
					else
						m_pot_intstat &= (~sub_mask);
				}
				else
				{
					state = 0;
				}
				sub_intstat = m_pot_intstat;
				break;

			case BUS_INT_VID_VIDUNIT:
				if (m_vid_intenable & sub_mask)
				{
					if (state)
						m_vid_intstat |= sub_mask;
					else
						m_vid_intstat &= (~sub_mask);
				}
				else
				{
					state = 0;
				}
				sub_intstat = m_vid_intstat;
				break;
		}

		if (state)
		{
			m_busvid_intstat |= mask;

			m_int_irq_cb(state);
		}
		else if(sub_intstat == 0x0)
		{
			m_busvid_intstat &= (~mask);

			if(m_busvid_intstat == 0x0)
			{
				m_int_irq_cb(state);
			}
		}
	}
}

inline uint32_t solo_asic_video_device::gfx_pack(int32_t r, int32_t g, int32_t b)
{
	return (
		  std::clamp(r, 0x00, 0xff) << 0x10
		| std::clamp(g, 0x00, 0xff) << 0x08
		| std::clamp(b, 0x00, 0xff) << 0x00
	);
}

inline int32_t solo_asic_video_device::gfx_output_luma(int32_t y)
{
	return std::min<int32_t>(y + Y_BLACK, 0xff);
}

inline uint32_t solo_asic_video_device::gfx_init_color() const
{
	// GFX_INITCOLOR in the gfxUnit's YCbCr compositing format
	return solo_asic_video_device::gfx_pack(
		solo_asic_video_device::gfx_output_luma((m_gfx_initcolor >> 0x10) & 0xff),
		((m_gfx_initcolor >> 0x08) & 0xff) ^ 0x80,
		((m_gfx_initcolor >> 0x00) & 0xff) ^ 0x80
	);
}

inline int32_t solo_asic_video_device::gfx_masked(int32_t fx, uint8_t mask)
{
	int32_t i = (fx > 0) ? ((fx + 0xff) >> 0x08) : (fx >> 0x08);

	return (int8_t)(i & mask);
}

inline int32_t solo_asic_video_device::gfx_masked(float f, uint8_t mask)
{
	return MASKED_INTF_TRUNC(f, mask);
}

inline int32_t solo_asic_video_device::gfx_422_masked(int32_t fx, uint8_t mask)
{
	return (int8_t)((fx >> 0x08) & mask);
}

inline int32_t solo_asic_video_device::gfx_422_masked(float f, uint8_t mask)
{
	return (int8_t)((int32_t)std::floor(f) & mask);
}

inline void solo_asic_video_device::gfx_add_read(uint32_t first, uint32_t last)
{
	if (!m_gfx_frame_reads.empty() && first >= m_gfx_frame_reads.back().first && first <= (m_gfx_frame_reads.back().second + 1))
		m_gfx_frame_reads.back().second = std::max(m_gfx_frame_reads.back().second, last);
	else
		m_gfx_frame_reads.emplace_back(first, last);
}

inline void solo_asic_video_device::draw_pixel(gfx_cel_t *cel, uint8_t a, int32_t r, int32_t g, int32_t b, uint32_t **out)
{
	gfx_alpha_type_t alpha_type;

	if (cel != NULL)
	{
		alpha_type = cel->alpha_type();

		if (a == ALPHA_OPAQUE || cel->global_alpha() != ALPHA_OPAQUE)
			a = cel->global_alpha();
	}
	else
	{
		alpha_type = gfx_alpha_type_t::ALPHA_TYPE_BG_TRANSPARENT;
	}

	if (a != ALPHA_TRANSPARENT)
	{
		if (a != ALPHA_OPAQUE)
		{
			int32_t fg_alpha = a;
			int32_t bg_alpha = (~a) & ALPHA_MASK;

			switch (alpha_type)
			{
				case ALPHA_TYPE_BLEND:
				{
					int32_t r_bg = ((*(*out) >> 0x10) & 0xff);
					int32_t g_bg = ((*(*out) >> 0x08) & 0xff);
					int32_t b_bg = ((*(*out) >> 0x00) & 0xff);

					r = ((fg_alpha * r) + (bg_alpha * r_bg)) / ALPHA_MASK;
					g = ((fg_alpha * g) + (bg_alpha * g_bg)) / ALPHA_MASK;
					b = ((fg_alpha * b) + (bg_alpha * b_bg)) / ALPHA_MASK;
					break;
				}

				case ALPHA_TYPE_BG_OPAQUE:
				{
					int32_t r_bg = ((*(*out) >> 0x10) & 0xff);
					int32_t g_bg = ((*(*out) >> 0x08) & 0xff);
					int32_t b_bg = ((*(*out) >> 0x00) & 0xff);

					r = ((fg_alpha * r) + (fg_alpha * r_bg)) / ALPHA_MASK;
					g = ((fg_alpha * g) + (fg_alpha * g_bg)) / ALPHA_MASK;
					b = ((fg_alpha * b) + (fg_alpha * b_bg)) / ALPHA_MASK;
					break;
				}

				case ALPHA_TYPE_BG_TRANSPARENT:
				{
					r = (fg_alpha * r) / ALPHA_MASK;
					g = (fg_alpha * g) / ALPHA_MASK;
					b = (fg_alpha * b) / ALPHA_MASK;
					break;
				}

				case ALPHA_TYPE_BRIGHTEN:
				{
					if (cel != NULL)
					{
						int32_t y  = cel->y_blend_color();
						int32_t Cr = ((cel->cr_blend_color() + UV_OFFSET) & 0xff) - UV_OFFSET;
						int32_t Cb = ((cel->cb_blend_color() + UV_OFFSET) & 0xff) - UV_OFFSET;
					
						y = ((((y + Y_BLACK) << 0x08) + UV_OFFSET) / Y_RANGE);
						int32_t r_bg = y + (((0x166 * Cr) + UV_OFFSET) >> 0x08);
						int32_t b_bg = y - (((0x1C7 * Cb) + UV_OFFSET) >> 0x08);
						int32_t g_bg = y + (((0x32 * b_bg) + (0x83 * r_bg) + UV_OFFSET) >> 0x08);
					
						r = ((fg_alpha * r) + (bg_alpha * r_bg)) / ALPHA_MASK;
						g = ((fg_alpha * g) + (bg_alpha * g_bg)) / ALPHA_MASK;
						b = ((fg_alpha * b) + (bg_alpha * b_bg)) / ALPHA_MASK;
					}
					break;
				}
				
				default:
				{
					break;
				}
			}
		}

		*(*out) = solo_asic_video_device::gfx_pack(r, g, b);
	}
}

template <solo_asic_video_device::gfx_blend_t Blend>
inline void solo_asic_video_device::draw_pixel_ycbcr(uint32_t *out, int32_t y, int32_t cb, int32_t cr, uint8_t a, const int32_t *brighten)
{
	if (a == ALPHA_OPAQUE && Blend != GFX_BLEND_BG_OPAQUE)
	{
		*out = solo_asic_video_device::gfx_pack(
			std::clamp<int32_t>(y,  Y_BLACK, Y_WHITE),
			std::clamp<int32_t>(cb, UV_MIN,  UV_MAX),
			std::clamp<int32_t>(cr, UV_MIN,  UV_MAX)
		);
	}
	else if (a == ALPHA_TRANSPARENT && (Blend == GFX_BLEND_BLEND || Blend == GFX_BLEND_BG_OPAQUE))
	{
		//
	}
	else
	{
		// SOLO multiplies the signed components separately in 8-bit fixed point. Alpha 0xff is exactly 1.0 rather than 255/256.
		const auto scale = [](int32_t value, int32_t alpha)
		{
			return (alpha == ALPHA_OPAQUE) ? value : ((value * alpha) >> 0x08);
		};

		int32_t bg_alpha = 0;
		int32_t y_bg = 0;
		int32_t cb_bg = 0;
		int32_t cr_bg = 0;

		if constexpr (Blend == GFX_BLEND_BRIGHTEN)
		{
			bg_alpha = (~a) & ALPHA_MASK;
			y_bg = brighten[0] - Y_BLACK;
			cb_bg = brighten[1] - UV_OFFSET;
			cr_bg = brighten[2] - UV_OFFSET;
		}
		else if constexpr (Blend == GFX_BLEND_BLEND || Blend == GFX_BLEND_BG_OPAQUE)
		{
			bg_alpha = (Blend == GFX_BLEND_BG_OPAQUE) ? ALPHA_MASK : ((~a) & ALPHA_MASK);
			y_bg = ((*out >> 0x10) & 0xff) - Y_BLACK;
			cb_bg = ((*out >> 0x08) & 0xff) - UV_OFFSET;
			cr_bg = ((*out >> 0x00) & 0xff) - UV_OFFSET;
		}

		*out = solo_asic_video_device::gfx_pack(
			std::clamp<int32_t>(scale(y  - Y_BLACK,   a) + scale(y_bg,  bg_alpha), 0, Y_RANGE) + Y_BLACK,
			std::clamp<int32_t>(scale(cb - UV_OFFSET, a) + scale(cb_bg, bg_alpha), UV_MIN - UV_OFFSET, UV_MAX - UV_OFFSET) + UV_OFFSET,
			std::clamp<int32_t>(scale(cr - UV_OFFSET, a) + scale(cr_bg, bg_alpha), UV_MIN - UV_OFFSET, UV_MAX - UV_OFFSET) + UV_OFFSET
		);
	}
}

template <gfx_texdata_type_t Type>
inline uint32_t solo_asic_video_device::texdata_index(const gfx_cel_rasterctx &ctx, auto u, auto v)
{
	int32_t texel_u;
	int32_t texel_v;

	if constexpr (Type == TEXDATA_TYPE_VQ8_422)
	{
		// One index byte covers a 2x2 texel block.
		texel_u = solo_asic_video_device::gfx_422_masked(u, ctx.umask) / 0x02;
		texel_v = solo_asic_video_device::gfx_422_masked(v, ctx.vmask) / 0x02;
	}
	else if constexpr (Type == TEXDATA_TYPE_DIR_422)
	{
		texel_u = solo_asic_video_device::gfx_422_masked(u, ctx.umask);
		texel_v = solo_asic_video_device::gfx_422_masked(v, ctx.vmask);
	}
	else
	{
		texel_u = solo_asic_video_device::gfx_masked(u, ctx.umask);
		texel_v = solo_asic_video_device::gfx_masked(v, ctx.vmask);
	}

	int32_t base = ctx.texdata_base + (texel_v * ctx.rowbytes);

	if constexpr (Type == TEXDATA_TYPE_DIR_444)
		base += texel_u * 0x04;
	else if constexpr (Type == TEXDATA_TYPE_VQ8_444 || Type == TEXDATA_TYPE_VQ8_422)
		base += texel_u;
	else if constexpr (Type == TEXDATA_TYPE_VQ4_444)
		base += texel_u >> 0x01;
	else
		base += texel_u * 0x02;

	return (base < 0) ? (uint32_t)ctx.texdata_base : (uint32_t)base;
}

template <gfx_texdata_type_t Type>
inline solo_asic_video_device::gfx_texel solo_asic_video_device::fetch_texel(gfx_cel_rasterctx &ctx, auto &u, auto &v)
{
	uint32_t index = texdata_index<Type>(ctx, u, v);

	if constexpr (Type == TEXDATA_TYPE_VQ4_444)
	{
		const bool low_nibble = solo_asic_video_device::gfx_masked(u, ctx.umask) & 0x1;
		ctx.advance_x(u, v);

		uint8_t color_idx = ctx.read(index >> 0x2) >> (((~index) & 0x3) << 0x3);

		return ctx.codebook[low_nibble ? (color_idx & 0xf) : (color_idx >> 0x4)];
	}
	else
	{
		ctx.advance_x(u, v);

		if constexpr (Type == TEXDATA_TYPE_DIR_444)
			return fetch444(ctx.read(index >> 0x2), ctx.global_alpha);
		else
			return ctx.codebook[(uint8_t)(ctx.read(index >> 0x2) >> (((~index) & 0x3) << 0x3))];
	}	
}

template <gfx_texdata_type_t Type, solo_asic_video_device::gfx_blend_t Blend>
inline void solo_asic_video_device::draw_pair(gfx_cel_rasterctx &ctx, uint32_t *out, auto &u, auto &v, auto second)
{
	if constexpr (Type == TEXDATA_TYPE_DIR_422 || Type == TEXDATA_TYPE_VQ8_422)
	{
		auto draw_422_single = [&](uint32_t *dest)
		{
			uint32_t index = solo_asic_video_device::texdata_index<Type>(ctx, u, v);
			uint32_t in;
			bool odd_texel;

			if constexpr (Type == TEXDATA_TYPE_VQ8_422)
			{
				// A vector is a 2x2 texel block. v selects the codebook word, u selects its Y byte. Both pixels share chroma
				uint8_t vector = ctx.read(index >> 0x2) >> (((~index) & 0x3) << 0x3);
				uint32_t entry = ctx.vq422_codebook_base + (vector * 2) + (solo_asic_video_device::gfx_422_masked(v, ctx.vmask) & 0x1);

				in = (entry < ctx.ram_words) ? ctx.ram[entry] : 0;
				odd_texel = solo_asic_video_device::gfx_422_masked(u, ctx.umask) & 0x1;
			}
			else
			{
				in = ctx.read(index >> 0x2);
				odd_texel = index & 0x2;
			}

			ctx.advance_x(u, v);

			// Move Y1 into Y0 so the odd texel is drawn as the first pixel
			if (odd_texel)
				in = (in & 0x00ffffff) | ((in & 0x0000ff00) << 0x10);

			draw422<Blend>(in, std::false_type(), dest, ctx.global_alpha, ctx.brighten, ctx.is_direct_422, ctx.transparent_422);
		};

		draw_422_single(out);

		if constexpr (decltype(second)::value)
			draw_422_single(out + 1);
		else
			ctx.advance_x(u, v);
	}
	else
	{
		gfx_texel texel0 = solo_asic_video_device::fetch_texel<Type>(ctx, u, v);
		gfx_texel texel1 = solo_asic_video_device::fetch_texel<Type>(ctx, u, v);

		if (!texel0.transparent)
			solo_asic_video_device::draw_pixel_ycbcr<Blend>(out, texel0.y, texel0.cb, texel0.cr, texel0.a, ctx.brighten);

		if constexpr (decltype(second)::value)
		{
			if (!texel1.transparent)
				solo_asic_video_device::draw_pixel_ycbcr<Blend>(out + 1, texel1.y, texel1.cb, texel1.cr, texel1.a, ctx.brighten);
		}
	}
}

template <gfx_texdata_type_t Type, solo_asic_video_device::gfx_blend_t Blend>
inline void solo_asic_video_device::draw_span(gfx_cel_rasterctx &ctx, uint32_t *out, uint32_t const *out_pairs_end, bool odd, auto &u, auto &v)
{
	for (; out < out_pairs_end; out += 2)
		draw_pair<Type, Blend>(ctx, out, u, v, std::true_type());
	if (odd)
		draw_pair<Type, Blend>(ctx, out, u, v, std::false_type());
}

template <solo_asic_video_device::gfx_blend_t Blend>
inline uint32_t *solo_asic_video_device::draw_unscaled422(gfx_cel_rasterctx &ctx, uint32_t *out, uint32_t const *out_pairs_end, int32_t &u, int32_t v)
{
	const int32_t row = ctx.texdata_base + (solo_asic_video_device::gfx_422_masked(v, ctx.vmask) * ctx.rowbytes);
	int32_t i = u >> 0x08;

	while (out < out_pairs_end)
	{
		const int32_t masked_i = i & ctx.umask;
		const int32_t wrap_at = (ctx.umask >= 0x80 && masked_i < 0x80) ? 0x7f : ctx.umask;
		const int32_t base = row + ((int8_t)masked_i * 0x02);
		int32_t pixelpair_cnt = std::min<int32_t>((out_pairs_end - out) >> 1, ((wrap_at - masked_i) >> 1) + 1);
		const uint32_t *src = &ctx.ram[ctx.texdata_base >> 0x2];

		uint32_t src_step = 0;
		if (base < 0)
		{
			pixelpair_cnt = 1;
		}
		else
		{
			src = &ctx.ram[base >> 0x2];
			src_step = 1;
		}

		ctx.track_read(src - ctx.ram, (src - ctx.ram) + ((pixelpair_cnt - 1) * src_step));

		for (int32_t k = 0; k < pixelpair_cnt; k++, out += 2, src += src_step)
			solo_asic_video_device::draw422<Blend>(*src, std::true_type(), out, ctx.global_alpha, ctx.brighten, ctx.is_direct_422, ctx.transparent_422);

		i += 2 * pixelpair_cnt;
	}

	u = i << 0x08;
	return out;
}

template <gfx_texdata_type_t Type, solo_asic_video_device::gfx_blend_t Blend>
void solo_asic_video_device::draw_lines(gfx_cel_t *cel, bitmap_rgb32 &bitmap, int32_t y_top, int32_t y_bottom)
{
	constexpr bool IS_VQ = (Type == TEXDATA_TYPE_VQ8_444 || Type == TEXDATA_TYPE_VQ4_444);
	constexpr uint32_t CODEBOOK_SIZE = (Type == TEXDATA_TYPE_VQ8_444) ? 256 : 16;
	constexpr int64_t STEPS_PER_PAIR = 2;

	const int32_t hstart = m_pot_draw_hstart;
	const int32_t hsize = m_pot_draw_hsize;

	gfx_cel_rasterctx ctx;
	ctx.ram = &m_hostram[0];
	ctx.ram_words = m_hostram.length();
	ctx.global_alpha = cel->global_alpha();
	ctx.is_direct_422 = (cel->texdata_type() == TEXDATA_TYPE_DIR_422) || (cel->texdata_type() == TEXDATA_TYPE_DIR_422A) || (Type == TEXDATA_TYPE_VQ8_422);
	ctx.transparent_422 = (cel->texdata_type() == TEXDATA_TYPE_DIR_422) || (Type == TEXDATA_TYPE_VQ8_422);
	ctx.vq422_codebook_base = cel->codebook_base();
	ctx.texdata_base = (int32_t)cel->c.texdata_base;
	ctx.rowbytes = cel->c.rowbytes;
	ctx.umask = cel->c.umask;
	ctx.vmask = cel->c.vmask;
	ctx.dux = (int32_t)(cel->c.dux * 256.0f);
	ctx.dvx = (int32_t)(cel->c.dvx * 256.0f);
	ctx.dux_float = cel->c.dux;
	ctx.dvx_float = cel->c.dvx;

	const bool unscaled = (ctx.dux == 0x100) && (ctx.dvx == 0) && ((ctx.umask & (ctx.umask + 1)) == 0);

	if constexpr (Blend == GFX_BLEND_BRIGHTEN)
	{
		ctx.brighten[0] = solo_asic_video_device::gfx_output_luma(cel->y_blend_color());
		ctx.brighten[1] = cel->cb_blend_color() ^ 0x80;
		ctx.brighten[2] = cel->cr_blend_color() ^ 0x80;
	}

	if constexpr (IS_VQ)
	{
		uint32_t codebook_base = cel->codebook_base();

		// A VQ4 Cel with no codebook base uses the internal codebook.
		const bool internal_codebook = (Type == TEXDATA_TYPE_VQ4_444) && (codebook_base == 0);

		for (uint32_t i = 0; i < CODEBOOK_SIZE; i++)
		{
			uint32_t entry;
			if (internal_codebook)
				entry = m_gfx_codebook[i];
			else
				entry = ((codebook_base + i) < ctx.ram_words) ? ctx.ram[codebook_base + i] : 0;

			ctx.codebook[i] = solo_asic_video_device::fetch444(entry, ctx.global_alpha);
		}

		if (!internal_codebook)
			solo_asic_video_device::gfx_add_read(codebook_base, codebook_base + CODEBOOK_SIZE - 1);
	}
	else if constexpr (Type == TEXDATA_TYPE_VQ8_422)
	{
		if (ctx.vq422_codebook_base < ctx.ram_words)
			solo_asic_video_device::gfx_add_read(ctx.vq422_codebook_base, std::min<uint32_t>(ctx.vq422_codebook_base + GFX_VQ422_CODEBOOK_WORDS - 1, ctx.ram_words - 1));
	}

	const bool vq422_odd_field = (Type == TEXDATA_TYPE_VQ8_422) && m_gfx_wb_vq422_odd;
	const float u_adjust = vq422_odd_field ? cel->c.durow_adjust : 0.0f;
	const float v_adjust = vq422_odd_field ? cel->c.dvrow_adjust : 0.0f;

	for (int32_t y = y_top; y < y_bottom; y++)
	{
		double x_left  = cel->c.xleftstart  + (cel->y_offset * cel->c.dx_left);
		double x_right = cel->c.xrightstart + (cel->y_offset * cel->c.dx_right);

		int32_t x_start = hstart + (                (hsize / 2) + INTR_TRUNC(x_left ) );
		int32_t x_end   = hstart + (std::min(hsize, (hsize / 2) + INTR_TRUNC(x_right)));

		if (x_start < hstart)
		{
			cel->advance_x_by(hstart - x_start);
			x_start = hstart;
		}

		if (x_start < x_end)
		{
			const int32_t width = x_end - x_start;
			const bool odd = width & 1;
			uint32_t *out = (&bitmap.pix(y)) + x_start;
			uint32_t const *out_pairs_end = out + (width & ~1);

			const int64_t steps = (int64_t)((width + 1) >> 1) * STEPS_PER_PAIR;
			auto fits = [&](int32_t start, int32_t step)
			{
				return (std::abs((int64_t)start) + (steps * std::abs((int64_t)step))) < (1 << 24);
			};

			const float u_start = cel->u + u_adjust;
			const float v_start = cel->v + v_adjust;

			int32_t u = (int32_t)(u_start * 256.0f);
			int32_t v = (int32_t)(v_start * 256.0f);

			if (fits(u, ctx.dux) && fits(v, ctx.dvx))
			{
				if constexpr (Type == TEXDATA_TYPE_DIR_422)
				{
					if (unscaled && (u & 0xff) == 0)
						out = solo_asic_video_device::draw_unscaled422<Blend>(ctx, out, out_pairs_end, u, v);
				}

				solo_asic_video_device::draw_span<Type, Blend>(ctx, out, out_pairs_end, odd, u, v);
			}
			else
			{
				float uf = u_start;
				float vf = v_start;

				solo_asic_video_device::draw_span<Type, Blend>(ctx, out, out_pairs_end, odd, uf, vf);
			}
		}

		cel->advance_y();
	}

	if (ctx.read_lo <= ctx.read_hi)
		solo_asic_video_device::gfx_add_read(ctx.read_lo, ctx.read_hi);
}

template <gfx_texdata_type_t Type>
void solo_asic_video_device::draw_lines_by_alpha(gfx_cel_t *cel, bitmap_rgb32 &bitmap, int32_t y_top, int32_t y_bottom)
{
	switch (cel->alpha_type())
	{
		case ALPHA_TYPE_BLEND:
			solo_asic_video_device::draw_lines<Type, GFX_BLEND_BLEND>(cel, bitmap, y_top, y_bottom);
			break;

		case ALPHA_TYPE_BG_OPAQUE:
			solo_asic_video_device::draw_lines<Type, GFX_BLEND_BG_OPAQUE>(cel, bitmap, y_top, y_bottom);
			break;

		case ALPHA_TYPE_BG_TRANSPARENT:
			solo_asic_video_device::draw_lines<Type, GFX_BLEND_BG_TRANSPARENT>(cel, bitmap, y_top, y_bottom);
			break;

		case ALPHA_TYPE_BRIGHTEN:
			solo_asic_video_device::draw_lines<Type, GFX_BLEND_BRIGHTEN>(cel, bitmap, y_top, y_bottom);
			break;
	}
}

inline void solo_asic_video_device::draw444(gfx_cel_t *cel, int8_t offset, uint32_t in0, uint32_t in1, uint32_t **out)
{
	int32_t a0  = (  in0 >> 0x08) & 0xff;
	int32_t y0  = (  in0 >> 0x18) & 0xff;
	if (a0 != ALPHA_TRANSPARENT && y0 != Y_TRANSPARENT && offset != 1)
	{
		int32_t Cr0 = (((in0 >> 0x00) + UV_OFFSET) & 0xff) - UV_OFFSET;
		int32_t Cb0 = (((in0 >> 0x10) + UV_OFFSET) & 0xff) - UV_OFFSET;
		y0 = ((((y0 + Y_BLACK) << 0x08) + UV_OFFSET) / Y_RANGE);
		int32_t r0 = (((0x166 * Cr0) + UV_OFFSET) >> 0x08);
		int32_t b0 = (((0x1C7 * Cb0) + UV_OFFSET) >> 0x08);
		int32_t g0 = (((0x32 * b0) + (0x83 * r0) + UV_OFFSET) >> 0x08);
		solo_asic_video_device::draw_pixel(cel, a0, (y0 + r0), (y0 - g0), (y0 + b0), out);
	}
	(*out)++;

	int32_t a1  = (  in1 >> 0x08) & 0xff;
	int32_t y1  = (  in1 >> 0x18) & 0xff;
	if (a1 != ALPHA_TRANSPARENT && y1 != Y_TRANSPARENT && offset != -1)
	{
		int32_t Cr1 = (((in1 >> 0x00) + UV_OFFSET) & 0xff) - UV_OFFSET;
		int32_t Cb1 = (((in1 >> 0x10) + UV_OFFSET) & 0xff) - UV_OFFSET;
		y1 = ((((y1 + Y_BLACK) << 0x08) + UV_OFFSET) / Y_RANGE);
		int32_t r1 = (((0x166 * Cr1) + UV_OFFSET) >> 0x08);
		int32_t b1 = (((0x1C7 * Cb1) + UV_OFFSET) >> 0x08);
		int32_t g1 = (((0x32 * b1) + (0x83 * r1) + UV_OFFSET) >> 0x08);
		solo_asic_video_device::draw_pixel(cel, a1, (y1 + r1), (y1 - g1), (y1 + b1), out);
	}
	(*out)++;
}

inline solo_asic_video_device::gfx_texel solo_asic_video_device::fetch444(uint32_t in, uint8_t global_alpha)
{
	gfx_texel texel;

	uint8_t a = (in >> 0x08) & 0xff;
	uint8_t y = (in >> 0x18) & 0xff;

	texel.y = solo_asic_video_device::gfx_output_luma(y);
	texel.cb = ((in >> 0x10) & 0xff) ^ 0x80;
	texel.cr = ((in >> 0x00) & 0xff) ^ 0x80;
	texel.transparent = (y == Y_TRANSPARENT);

	if (texel.transparent)
		texel.a = ALPHA_TRANSPARENT;
	else if (a == ALPHA_OPAQUE)
		texel.a = global_alpha;
	else if (global_alpha == ALPHA_OPAQUE)
		texel.a = a;
	else
		texel.a = (uint32_t(a) * global_alpha) >> 0x08;

	return texel;
}

inline void solo_asic_video_device::draw422(gfx_cel_t *cel, int8_t offset, uint32_t in, uint32_t **out)
{
	int32_t Cb = ((in >> 0x10) & 0xff) - UV_OFFSET;
	int32_t Cr = ((in >> 0x00) & 0xff) - UV_OFFSET;

	int32_t r = ((0x166 * Cr) + UV_OFFSET) >> 0x08;
	int32_t b = ((0x1C7 * Cb) + UV_OFFSET) >> 0x08;
	int32_t g = ((0x32 * b) + (0x83 * r) + UV_OFFSET) >> 0x08;

	int32_t y0 = (in >> 0x18) & 0xff;
	if (y0 != Y_TRANSPARENT && offset != 1)
	{
		uint8_t a0 = 0xff;
		y0 = ((((y0 - Y_BLACK) << 0x08) + UV_OFFSET) / Y_RANGE);
		solo_asic_video_device::draw_pixel(cel, a0, (y0 + r), (y0 - g), (y0 + b), out);
	}
	(*out)++;

	int32_t y1 = (in >> 0x08) & 0xff;
	if (y1 != Y_TRANSPARENT && offset != -1)
	{
		uint8_t a1 = 0xff;
		y1 = ((((y1 - Y_BLACK) << 0x08) + UV_OFFSET) / Y_RANGE);
		solo_asic_video_device::draw_pixel(cel, a1, (y1 + r), (y1 - g), (y1 + b), out);
	}
	(*out)++;
}

template <solo_asic_video_device::gfx_blend_t Blend>
inline void solo_asic_video_device::draw422(uint32_t in, auto second, uint32_t *out, uint8_t global_alpha, const int32_t *brighten, bool is_direct_422, bool transparent_422)
{
	const uint32_t chroma_bias = is_direct_422 ? 0x80 : 0;

	int32_t cb = ((in >> 0x10) & 0xff) ^ chroma_bias;
	int32_t cr = ((in >> 0x00) & 0xff) ^ chroma_bias;

	uint8_t y0 = (in >> 0x18) & 0xff;
	if (!transparent_422 || y0 != Y_TRANSPARENT)
	{
		int32_t yy = is_direct_422 ? (transparent_422 ? solo_asic_video_device::gfx_output_luma(y0) : y0 + Y_BLACK) : (y0 < Y_BLACK ? y0 + 256 : y0);
		solo_asic_video_device::draw_pixel_ycbcr<Blend>(out, yy, cb, cr, global_alpha, brighten);
	}

	if constexpr (decltype(second)::value)
	{
		uint8_t y1 = (in >> 0x08) & 0xff;
		if (!transparent_422 || y1 != Y_TRANSPARENT)
		{
			int32_t yy = is_direct_422 ? (transparent_422 ? solo_asic_video_device::gfx_output_luma(y1) : y1 + Y_BLACK) : (y1 < Y_BLACK ? y1 + 256 : y1);
			solo_asic_video_device::draw_pixel_ycbcr<Blend>(out + 1, yy, cb, cr, global_alpha, brighten);
		}
	}
}

bool solo_asic_video_device::gfxunit_frame_unchanged()
{
	const uint32_t *snapshot = m_gfx_frame_snapshot.data();
	for (const auto &[first, last] : m_gfx_frame_reads)
	{
		size_t count = last - first + 1;
		if (std::memcmp(&m_hostram[first], snapshot, count * sizeof(uint32_t)) != 0)
			return false;

		snapshot += count;
	}

	return true;
}

bool solo_asic_video_device::gfxunit_frame_snapshot()
{
	size_t total = 0;
	for (const auto &[first, last] : m_gfx_frame_reads)
	{
		if (last >= m_hostram.length())
			return false;

		total += last - first + 1;
	}

	if (total > GFX_FRAME_CACHE_MAX_WORDS)
	{
		return false;
	}
	else
	{
		m_gfx_frame_snapshot.resize(total);

		uint32_t *snapshot = m_gfx_frame_snapshot.data();
		for (const auto &[first, last] : m_gfx_frame_reads)
		{
			size_t count = last - first + 1;
			std::copy_n(&m_hostram[first], count, snapshot);
			snapshot += count;
		}

		return true;
	}
}

void solo_asic_video_device::cache_blank_rgb32()
{
	uint32_t color = 
		  (((m_pot_blank_color >> 0x10) & 0xff) << 0x18)
		| (((m_pot_blank_color >> 0x08) & 0xff) << 0x10)
		| (((m_pot_blank_color >> 0x10) & 0xff) << 0x08)
		| (((m_pot_blank_color >> 0x00) & 0xff) << 0x00);

	uint32_t *cached_blank_rgb32 = m_cached_blank_rgb32;
	solo_asic_video_device::draw422(NULL, 0, color, &cached_blank_rgb32);
}

inline void solo_asic_video_device::blank_fill(uint32_t **dest, uint32_t count, bool update_cursor)
{
	if (m_cached_blank_rgb32[0] == m_cached_blank_rgb32[1])
	{
		std::fill_n(*dest, count, m_cached_blank_rgb32[0]);
	}
	else
	{
		for (uint32_t i = 0; i < count; i += 2)
		{
			*(*dest + i) = m_cached_blank_rgb32[0];

			if ((i + 1) < count)
				*(*dest + i + 1) = m_cached_blank_rgb32[1];
		}
	}

	if(update_cursor)
		*dest = *dest + count;
}

// returns MAME's bitmap row from a yMap entry's first line (topLine counts from the picture's center)
inline int32_t solo_asic_video_device::gfxunit_block_top(const gfx_ymap_t *ymap) const
{
	return (int32_t)m_pot_draw_vstart + ((int32_t)m_pot_draw_vsize / 2) + ymap->line_top() + m_gfx_wb_yshift;
}

inline void solo_asic_video_device::gfxunit_draw_cel(gfx_ymap_t *ymap, gfx_cel_t *cel, bitmap_rgb32 &bitmap)
{
	cel->texdata_start();

	const int32_t block_top = solo_asic_video_device::gfxunit_block_top(ymap);
	int32_t y_top    = block_top + cel->top_offset();
	int32_t y_bottom = std::min(m_gfx_clip_bottom, block_top + (ymap->line_span() - cel->bottom_offset()));

	if (y_top < m_gfx_clip_top)
	{
		cel->advance_y_by(m_gfx_clip_top - y_top);
		y_top = m_gfx_clip_top;
	}

	// Hack to force YDKJ to not draw the last line (the line is broken)
	if(ymap->line_cnt() == 210 && ymap->line_top() >= 2 && ymap->line_top() <= 4)
	{
		y_bottom -= 1;
	}

	switch (cel->texdata_type())
	{
		case TEXDATA_TYPE_DIR_422O:
		case TEXDATA_TYPE_DIR_422A:
		case TEXDATA_TYPE_DIR_422:
			solo_asic_video_device::draw_lines_by_alpha<TEXDATA_TYPE_DIR_422>(cel, bitmap, y_top, y_bottom);
			break;

		case TEXDATA_TYPE_VQ8_444:
			solo_asic_video_device::draw_lines_by_alpha<TEXDATA_TYPE_VQ8_444>(cel, bitmap, y_top, y_bottom);
			break;

		case TEXDATA_TYPE_VQ8_422:
			solo_asic_video_device::draw_lines_by_alpha<TEXDATA_TYPE_VQ8_422>(cel, bitmap, y_top, y_bottom);
			break;

		case TEXDATA_TYPE_VQ4_444:
			solo_asic_video_device::draw_lines_by_alpha<TEXDATA_TYPE_VQ4_444>(cel, bitmap, y_top, y_bottom);
			break;

		case TEXDATA_TYPE_DIR_444:
			solo_asic_video_device::draw_lines_by_alpha<TEXDATA_TYPE_DIR_444>(cel, bitmap, y_top, y_bottom);
			break;

		default:
			break;
	}
}

inline void solo_asic_video_device::gfxunit_exec_cel_loaddata(gfx_ymap_t *ymap, gfx_cel_t *cel)
{
	switch (cel->loaddata_type())
	{
		case gfx_loaddata_type_t::LOADDATA_TYPE_CODEBOOK:
		{
			const uint32_t base = cel->texdata_base();

			for (uint32_t i = 0; i < GFX_CODEBOOK_SIZE; i++)
				m_gfx_codebook[i] = ((base + i) < m_hostram.length()) ? m_hostram[base + i] : 0;

			if (base < m_hostram.length())
				solo_asic_video_device::gfx_add_read(base, std::min<uint32_t>(base + GFX_CODEBOOK_SIZE - 1, m_hostram.length() - 1));
			break;
		}

		case gfx_loaddata_type_t::LOADDATA_TYPE_INIT_COLOR:
			m_gfx_initcolor = cel->texdata_base();
			break;

		case gfx_loaddata_type_t::LOADDATA_TYPE_YMAP_BASE_MASTER:
		case gfx_loaddata_type_t::LOADDATA_TYPE_CELS_BASE_MASTER:
			solo_asic_video_device::gfxunit_load_base_master(
				ymap,
				cel->loaddata_type(),
				(cel->texdata_base() << 2) & (~0xfc000003)
			);
			break;

		case gfx_loaddata_type_t::LOADDATA_TYPE_YMAP_BASE:
			m_gfx_ymap_base = (cel->texdata_base() << 2) & (~0xfc000003);
			break;

		case gfx_loaddata_type_t::LOADDATA_TYPE_CELS_BASE:
			m_gfx_cels_base = (cel->texdata_base() << 2) & (~0xfc000003);
			break;

		default:
			break;
	}
}

inline void solo_asic_video_device::gfxunit_load_base_master(gfx_ymap_t *ymap, gfx_loaddata_type_t base_type, uint32_t base_addr)
{
	const int32_t block_top = solo_asic_video_device::gfxunit_block_top(ymap);
	const int32_t first_line = std::max(block_top, m_gfx_clip_top);

	if (first_line < std::min(block_top + ymap->line_span(), m_gfx_clip_bottom))
	{
		// To match the box it's about +2 MAME bitmap lines after this (next HSYNC) where the master base is copied to the current base.
		const int32_t line = first_line + 2;

		if (!m_gfx_split || line <= m_gfx_split_line)
		{
			const bool same_line = m_gfx_split && line == m_gfx_split_line;

			uint32_t new_ymap_master = same_line ? m_gfx_split_ymap_master : m_gfx_ymap_base_master;
			uint32_t new_cels_master = same_line ? m_gfx_split_cels_master : m_gfx_cels_base_master;

			if (base_type == LOADDATA_TYPE_YMAP_BASE_MASTER)
				new_ymap_master = base_addr;
			else
				new_cels_master = base_addr;

			if (same_line || new_ymap_master != m_gfx_ymap_base_master || new_cels_master != m_gfx_cels_base_master)
			{
				m_gfx_split = true;
				m_gfx_split_line = line;
				m_gfx_split_ymap_master = new_ymap_master;
				m_gfx_split_cels_master = new_cels_master;
			}
		}
	}
}

inline void solo_asic_video_device::gfxunit_draw_cels(bitmap_rgb32 &bitmap)
{
	m_gfx_clip_top = (int32_t)m_pot_draw_vstart;
	m_gfx_clip_bottom = std::min((int32_t)(m_pot_draw_vstart + m_pot_draw_vsize), (int32_t)bitmap.height());

	for (uint32_t pass_idx = 0; pass_idx < GFX_MAX_MASTER_PASSES; pass_idx++)
	{
		if (!solo_asic_video_device::gfxunit_enumerate_cels(bitmap))
			break; // Cel enumeration never came back with a changed master base

		m_gfx_ymap_base_master = m_gfx_split_ymap_master;
		m_gfx_cels_base_master = m_gfx_split_cels_master;

		if (m_gfx_split_line >= m_gfx_clip_bottom)
			break; // No need to process this since the master load happened below the picture

		// Redraw the rows from the split down with the new masters.
		const uint32_t init_color = solo_asic_video_device::gfx_init_color();
		const int32_t x0 = std::min((int32_t)m_pot_draw_hstart, (int32_t)bitmap.width());
		const int32_t x1 = std::min((int32_t)(m_pot_draw_hstart + m_pot_draw_hsize), (int32_t)bitmap.width());

		for (int32_t y = m_gfx_split_line; y < m_gfx_clip_bottom; y++)
			std::fill_n(&bitmap.pix(y) + x0, x1 - x0, init_color);

		m_gfx_clip_top = m_gfx_split_line;
	}

	m_gfx_clip_top = (int32_t)m_pot_draw_vstart;
	m_gfx_clip_bottom = (int32_t)(m_pot_draw_vstart + m_pot_draw_vsize);
}

inline bool solo_asic_video_device::gfxunit_enumerate_cels(bitmap_rgb32 &bitmap)
{
	m_gfx_ymap_base = m_gfx_ymap_base_master;
	m_gfx_cels_base = m_gfx_cels_base_master;
	m_gfx_split = false;

	uint32_t ymccnt = 0;
	for (uint32_t ymidx = 0; ymidx < GFX_MAX_YMAPS; ymidx++)
	{
		gfx_ymap_t ymap;
		uint32_t ymap_ptr = (m_gfx_ymap_base + ymccnt) >> 0x2;

		memcpy(ymap.data, &m_hostram[ymap_ptr], sizeof(ymap.data));
		solo_asic_video_device::gfx_add_read(ymap_ptr, ymap_ptr);

		ymccnt += sizeof(ymap.data);

		ymap.index = ymidx;

		if (m_video_debug_capture && !ymap.disabled())
			osd_printf_info(
				"\tymap[%u] addr=0x%08x raw=0x%08x top=%d lines=%u cel_size=%u block=0x%03x\n",
				ymidx,
				ymap_ptr << 2,
				ymap.data[0],
				ymap.line_top(),
				ymap.line_cnt(),
				uint32_t(ymap.cel_size()),
				ymap.celblk_ptr()
			);

		if (ymap.disabled())
		{
			continue;
		}
		else if (ymap.line_top() == GFX_TERMINATION_LINE)
		{
			break;
		}
		else
		{
			gfx_cel_t cel = {
				.data = {
					0x00000000,
					0x00000000,
					0x00100000, // duxCenter   = 0x0010
					0xff000000, // globalAlpha = 0x00ff
					0x00000000,
					0x00000000,
					0x00000100, // dvRowAdjust = 0x0100
					0x00000000,
					0x00000000,
					0x00000000,
					0xffff0000, // uMask = 0xff, vMask = 0xff
					0x00dbdbdb  // YBlendColor = 0xdb, CbBlendColor = 0xdb, CrBlendColor = 0xdb
				}
			};

			uint32_t cel_ptr = (m_gfx_cels_base >> 0x2) + (ymap.celblk_ptr() << 0x1);
			int32_t cel_size = ymap.cel_size();

			for (uint32_t clidx = 0; clidx < GFX_MAX_CELS; clidx++)
			{
				cel.index = clidx;

				memcpy(cel.data, &m_hostram[cel_ptr], cel_size);
				solo_asic_video_device::gfx_add_read(cel_ptr, cel_ptr + (cel_size >> 0x2) - 1);

				if (cel_size == CELRECORD_SIZE_MICRO_CEL && cel.texdata_type() == TEXDATA_TYPE_VQ4_444)
					cel.rowbytes_to_xrightstart();

				if (m_video_debug_capture && m_video_debug_cels++ < DBG_GFX_MAX_CAPTURE_CELS)
				{
					static const char *const formats[] = {
						"VQ8_422",
						"DIR_422",
						"VQ8_444",
						"DIR_444",
						"DIR_422O",
						"DIR_422A",
						"LOADDATA",
						"VQ4_444"
					};

					osd_printf_info(
						"\t\tcel[%u:%u] addr=0x%08x mode=0x%02x format=%s last=%u raw=0x%08x 0x%08x 0x%08x 0x%08x\n",
						ymidx,
						clidx,
						cel_ptr << 2,
						cel.mode(),
						formats[cel.texdata_type()],
						cel.islast(),
						cel.data[0],
						cel.data[1],
						cel.data[2],
						cel.data[3]
					);

					if (cel.texdata_type() == TEXDATA_TYPE_LOADDATA)
					{
						osd_printf_info(
							"\t\t\tload type=%u value=0x%06x\n",
							uint32_t(cel.loaddata_type()),
							cel.texdata_base()
						);
					}
					else
					{
						osd_printf_info(
							"\t\t\ttexture=0x%08x source=%u rowbytes=%u offsets=%u,%u x=%.3f..%.3f dx=%.3f,%.3f\n",
							cel.texdata_base() << 2,
							uint32_t(cel.texdata_src()),
							cel.rowbytes(),
							cel.top_offset(),
							cel.bottom_offset(),
							cel.xleftstart(),
							cel.xrightstart(),
							cel.dx_left(),
							cel.dx_right()
						);

						osd_printf_info(
							"\t\t\tuv=(%.3f,%.3f) dx=(%.3f,%.3f) drow=(%.3f,%.3f) mask=0x%02x,0x%02x alpha=%u blend=%u color=0x%02x,0x%02x,0x%02x\n",
							cel.ustart(),
							cel.vstart(),
							cel.dux(),
							cel.dvx(),
							cel.durow_adjust(),
							cel.dvrow_adjust(),
							cel.umask(),
							cel.vmask(),
							cel.global_alpha(),
							uint32_t(cel.alpha_type()),
							cel.y_blend_color(),
							cel.cb_blend_color(),
							cel.cr_blend_color()
						);

						if (cel.texdata_type() == TEXDATA_TYPE_VQ8_444 || cel.texdata_type() == TEXDATA_TYPE_VQ4_444)
							osd_printf_info(
								"\t\t\tcodebook=0x%08x entries=%u%s\n",
								cel.codebook_base() << 2,
								cel.texdata_type() == TEXDATA_TYPE_VQ8_444 ? 256 : 16,
								(uint64_t(cel.codebook_base()) + (cel.texdata_type() == TEXDATA_TYPE_VQ8_444 ? 256 : 16) > m_hostram.length()) ? " (outside RAM)" : ""
							);
					}
				}

				
				if (cel.texdata_type() == gfx_texdata_type_t::TEXDATA_TYPE_LOADDATA)
					solo_asic_video_device::gfxunit_exec_cel_loaddata(&ymap, &cel);
				else
					solo_asic_video_device::gfxunit_draw_cel(&ymap, &cel, bitmap);

				if (cel.islast())
					break;
				else
					cel_ptr += (cel_size >> 0x2);
			}
		}
	}

	return m_gfx_split;
}

bool solo_asic_video_device::gfxunit_writeback_enabled() const
{
	constexpr uint32_t WB_CNTL = (GFX_FCNTL_EN | GFX_FCNTL_WRITEBACKEN);

	return ((m_gfx_cntl & (WB_CNTL | GFX_FCNTL_SOFTRESET)) == WB_CNTL) && (m_gfx_wbdconfig & GFX_WB_ENABLES);
}

void solo_asic_video_device::gfxunit_writeback_schedule()
{
	if (solo_asic_video_device::gfxunit_writeback_enabled())
		m_gfx_writeback_timer->adjust(attotime::zero);
	else
		m_gfx_writeback_timer->adjust(attotime::never);
}

void solo_asic_video_device::gfxunit_writeback_store(const bitmap_rgb32 &field, uint32_t first_line, uint64_t base)
{
	// Converts the composited 4:4:4 lines back to 4:2:2 (Y0 Cb Y1 Cr) in host RAM.

	const uint32_t width = field.width();
	const uint32_t height = field.height();
	const uint64_t field_step = uint64_t(width + (m_gfx_wbstride & GFX_WB_SIZE_MASK)) * BYTES_PER_PIXEL * 2;

	for (uint32_t y = first_line; y < height; y += 2)
	{
		const uint64_t line = base + ((y / 2) * field_step);
		const uint32_t *src = &field.pix(y);

		for (uint32_t x = 0; x < width; x += 2)
		{
			const uint64_t word = (line + (x * BYTES_PER_PIXEL)) >> 2;
			if (word >= m_hostram.length())
				break;

			const uint32_t p0 = src[x + 0];
			const uint32_t p1 = src[x + 1];
			const uint32_t y0 = (p0 >> 0x10) & 0xff;
			const uint32_t y1 = (p1 >> 0x10) & 0xff;
			const uint32_t cb = (((p0 >> 0x08) & 0xff) + ((p1 >> 0x08) & 0xff)) / 2;
			const uint32_t cr = (((p0 >> 0x00) & 0xff) + ((p1 >> 0x00) & 0xff)) / 2;

			m_hostram[word] = (y0 << 0x18) | (cb << 0x10) | (y1 << 0x08) | cr;
		}
	}
}

TIMER_CALLBACK_MEMBER(solo_asic_video_device::gfxunit_writeback)
{
	if (solo_asic_video_device::gfxunit_writeback_enabled())
	{
		const uint32_t mode = m_gfx_wbdconfig & GFX_WB_ENABLES;
		const bool frame = (mode & GFX_WB_SCREEN);
		const bool even = !frame && (mode & GFX_WB_EVEN);

		if (!(m_gfx_wbdconfig & GFX_WB_REPEAT))
			m_gfx_wbdconfig &= (~mode);

		const uint32_t width = m_gfx_wbdlsize & GFX_WB_SIZE_MASK & ~1u;
		const uint32_t height = m_gfx_activelines & GFX_WB_SIZE_MASK;

		if (width && height)
		{
			const uint32_t init_color = solo_asic_video_device::gfx_init_color();

			bitmap_rgb32 fields[2];
			for (int i = 0; i < (frame ? 2 : 1); i++)
			{
				fields[i].allocate(width, height);
				fields[i].fill(init_color);
			}

			const uint32_t pot_draw_hstart = m_pot_draw_hstart;
			const uint32_t pot_draw_hsize = m_pot_draw_hsize;
			const uint32_t pot_draw_vstart = m_pot_draw_vstart;
			const uint32_t pot_draw_vsize = m_pot_draw_vsize;

			m_pot_draw_hstart = 0;
			m_pot_draw_hsize = width;
			m_pot_draw_vstart = 0;
			m_pot_draw_vsize = height;

			m_gfx_frame_reads.clear();
			if (m_gfx_ymap_base_master != 0x80000000)
			{
				m_gfx_wb_vq422_odd = (!frame && !even);
				solo_asic_video_device::gfxunit_draw_cels(fields[0]);
				m_gfx_wb_vq422_odd = false;

				if (frame)
				{
					m_gfx_wb_yshift = -1;
					solo_asic_video_device::gfxunit_draw_cels(fields[1]);
					m_gfx_wb_yshift = 0;
				}
			}

			m_pot_draw_hstart = pot_draw_hstart;
			m_pot_draw_hsize = pot_draw_hsize;
			m_pot_draw_vstart = pot_draw_vstart;
			m_pot_draw_vsize = pot_draw_vsize;

			m_gfx_frame_valid = false;

			if (frame)
			{
				const uint64_t line_step = uint64_t(width + (m_gfx_wbstride & GFX_WB_SIZE_MASK)) * BYTES_PER_PIXEL;

				solo_asic_video_device::gfxunit_writeback_store(fields[0], 0, m_gfx_wbdstart);
				solo_asic_video_device::gfxunit_writeback_store(fields[1], 1, m_gfx_wbdstart + line_step);
			}
			else
			{
				solo_asic_video_device::gfxunit_writeback_store(fields[0], even ? 1 : 0, m_gfx_wbdstart);
			}
		}

		solo_asic_video_device::set_video_irq(BUS_INT_VID_GFXUNIT, GFX_INT_RANGEINT_WBEOFL | ((frame || even) ? GFX_INT_RANGEINT_WBEOF : 0), 1);

		if (m_gfx_wbdconfig & GFX_WB_REPEAT)
			m_gfx_writeback_timer->adjust(m_screen->frame_period() * (frame ? 2 : 1));
	}
}

uint32_t solo_asic_video_device::gfxunit_screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	auto profile = g_profiler.start(PROFILER_DRAWGFX);

	uint32_t screen_width  = bitmap.width();
	uint32_t screen_height = bitmap.height();

	bool screen_enabled = (m_pot_cntl & POT_FCNTL_EN) && (m_gfx_cntl & GFX_FCNTL_EN);

	m_vid_cstart = m_vid_nstart;
	m_vid_csize = m_vid_nsize;

	m_vid_frame_valid = false;

	m_vid_cline = screen_height - 1;
	if (m_pot_draw_hintline < screen_height)
		solo_asic_video_device::set_video_irq(BUS_INT_VID_POTUNIT, POT_INT_HSYNC, 1);

	bool draw_cels = (m_gfx_ymap_base_master != 0x80000000);

	const gfx_frame_state frame_state = {
		.screen_width     = screen_width,
		.screen_height    = screen_height,
		.screen_enabled   = screen_enabled,
		.draw_cels        = draw_cels,
		.draw_hstart      = m_pot_draw_hstart,
		.draw_hsize       = m_pot_draw_hsize,
		.draw_vstart      = m_pot_draw_vstart,
		.draw_vsize       = m_pot_draw_vsize,
		.blank_rgb32      = { m_cached_blank_rgb32[0], m_cached_blank_rgb32[1] },
		.init_color       = m_gfx_initcolor,
		.ymap_base_master = m_gfx_ymap_base_master,
		.cels_base_master = m_gfx_cels_base_master,
		.codebook         = m_gfx_codebook
	};

	if (machine().options().wtvvid_debug())
	{
		std::string summary = util::string_format(
			"SOLO gfxUnit enabled=%u screen=%ux%u viewport=%u,%u %ux%u pot=0x%08x gfx=0x%08x ymap=0x%08x cels=0x%08x irq=0x%08x/0x%08x",
			screen_enabled,
			screen_width, screen_height,
			m_pot_draw_hstart, m_pot_draw_vstart,
			m_pot_draw_hsize, m_pot_draw_vsize,
			m_pot_cntl,
			m_gfx_cntl,
			m_gfx_ymap_base_master,
			m_gfx_cels_base_master,
			m_gfx_intstat,
			m_gfx_intenable
		);

		if (summary != m_video_debug_summary)
		{
			osd_printf_info(
				"wtvvid[frame=%llu]: %s\n",
				uint64_t(screen.frame_number()),
				summary
			);

			m_video_debug_summary = std::move(summary);
		}
	}

	const bool should_capture_debug =
		machine().options().wtvvid_debug() >= 2
		&& !m_video_debug_captured
		&& screen_enabled
		&& draw_cels
		&& screen.frame_number() >= uint64_t(machine().options().wtvvid_gfx_startframe());

	const bool frame_unchanged =
		m_gfx_frame_valid
		&& frame_state == m_gfx_frame_state
		&& solo_asic_video_device::gfxunit_frame_unchanged();

	if (!should_capture_debug && frame_unchanged)
		return UPDATE_HAS_NOT_CHANGED;

	// Cels are clipped to the exact potUnit viewport, including odd pixel edges. The YCbCr to RGB conversion must cover that same range.
	uint32_t active_x_start = std::min(screen_width, m_pot_draw_hstart);
	uint32_t active_x_end   = std::min(screen_width, m_pot_draw_hstart + m_pot_draw_hsize);
	uint32_t active_y_start = std::min(screen_height, m_pot_draw_vstart);
	uint32_t active_y_end   = std::min(screen_height, m_pot_draw_vstart + m_pot_draw_vsize);

	const uint32_t init_color = solo_asic_video_device::gfx_init_color();

	// Clears active area.
	for (uint32_t y = 0; y < screen_height; y++)
	{
		uint32_t *line = &bitmap.pix(y);

		bool row_is_active = (
			screen_enabled
			&& y >= m_pot_draw_vstart
			&& y < (m_pot_draw_vstart + m_pot_draw_vsize)
		);

		if (row_is_active)
		{
			// Make sure active area is clear
			std::fill_n(line + active_x_start, active_x_end - active_x_start, init_color);

			// Non-active area uses blank color
			solo_asic_video_device::blank_fill(&line, active_x_start, false);                          // Left
			uint32_t *line_right_ptr = line + active_x_end;
			solo_asic_video_device::blank_fill(&line_right_ptr, (screen_width - active_x_end), false); // Right
		}
		else
		{
			// Whole line isn't active so blank the whole thing
			solo_asic_video_device::blank_fill(&line, screen_width, false);
		}
	}

	// Now draw Cels
	m_gfx_frame_reads.clear();

	if (draw_cels && screen_enabled)
	{
		m_video_debug_capture =
			machine().options().wtvvid_debug() >= 2
			&& !m_video_debug_captured
			&& screen_enabled
			&& screen.frame_number() >= uint64_t(machine().options().wtvvid_gfx_startframe());

		if (m_video_debug_capture)
		{
			m_video_debug_cels = 0;
			osd_printf_info(
				"wtvvid[frame=%llu]: SOLO gfxUnit Cels (maximum %u cels)\n",
				uint64_t(screen.frame_number()),
				DBG_GFX_MAX_CAPTURE_CELS
			);
		}

		solo_asic_video_device::gfxunit_draw_cels(bitmap);

		if (m_video_debug_capture)
		{
			osd_printf_info(
				"\tcapture complete, cels=%u%s\n",
				m_video_debug_cels,
				m_video_debug_cels > DBG_GFX_MAX_CAPTURE_CELS ? " (details truncated)" : ""
			);

			m_video_debug_captured = true;
			m_video_debug_capture = false;
		}
	}

	// The gfxUnit composites in YCbCr. Only the active area is converted, the blanking around it is already host RGB.
	if (screen_enabled)
	{
		for (uint32_t y = active_y_start; y < active_y_end; y++)
			solo_asic_video_device::gfxunit_draw_line_rgb(&bitmap.pix(y) + active_x_start, active_x_end - active_x_start);
	}

	m_gfx_frame_state = frame_state;
	m_gfx_frame_valid = solo_asic_video_device::gfxunit_frame_snapshot();

	return 0;
}

uint32_t solo_asic_video_device::vid_line_scale() const
{
	return (!(m_pot_cntl & POT_FCNTL_USEGFX) && (m_pot_cntl & POT_FCNTL_PROGRESSIVE)) ? 2 : 1;
}

uint32_t solo_asic_video_device::vid_buffer_line(uint32_t frame_line, uint32_t frame_lines) const
{
	bool dma_interlaced = (m_vid_dmacntl & VID_DMACNTL_ITRLEN);
	bool display_interlaced = !(m_pot_cntl & POT_FCNTL_PROGRESSIVE);

	uint32_t field_lines = (frame_lines + 1) / 2;

	if (dma_interlaced == display_interlaced)
		return frame_line;
	else if (display_interlaced)
		return (frame_line & 1) ? (field_lines + (frame_line >> 1)) : (frame_line >> 1);
	else
		return (frame_line < field_lines) ? (frame_line * 2) : (((frame_line - field_lines) * 2) + 1);
}

inline void solo_asic_video_device::gfxunit_draw_line_rgb(uint32_t *line, uint32_t count)
{
	// Converts a line of composited (Y << 16 | Cb << 8 | Cr) pixels to host RGB in place.

	const gfx_tables &t = s_gfx_tables;

	for (uint32_t i = 0; i < count; i++)
	{
		uint32_t pixel = line[i];

		int32_t yy = t.y422[(pixel >> 0x10) & 0xff];
		int32_t r = t.cr_r[(pixel >> 0x00) & 0xff];
		int32_t b = t.cb_b[(pixel >> 0x08) & 0xff];
		int32_t g = ((0x32 * b) + (0x83 * r) + UV_OFFSET) >> 0x08;

		line[i] =
			  t.clamp_r[gfx_tables::CLAMP_BIAS + yy + r]
			| t.clamp_g[gfx_tables::CLAMP_BIAS + yy - g]
			| t.clamp_b[gfx_tables::CLAMP_BIAS + yy + b];
	}
}

inline void solo_asic_video_device::vidunit_draw_line(const uint32_t *in, uint32_t words, uint32_t *out)
{
	const gfx_tables &t = s_gfx_tables;

	for (uint32_t i = 0; i < words; i++, out += 2)
	{
		uint32_t pixels = in[i];

		int32_t r = t.cr_r[(pixels >> 0x00) & 0xff];
		int32_t b = t.cb_b[(pixels >> 0x10) & 0xff];
		int32_t g = ((0x32 * b) + (0x83 * r) + UV_OFFSET) >> 0x08;

		const uint32_t *clamp_r = t.clamp_r + gfx_tables::CLAMP_BIAS + r;
		const uint32_t *clamp_g = t.clamp_g + gfx_tables::CLAMP_BIAS - g;
		const uint32_t *clamp_b = t.clamp_b + gfx_tables::CLAMP_BIAS + b;

		int32_t y0 = t.y422[(pixels >> 0x18) & 0xff];
		int32_t y1 = t.y422[(pixels >> 0x08) & 0xff];

		out[0] = clamp_r[y0] | clamp_g[y0] | clamp_b[y0];
		out[1] = clamp_r[y1] | clamp_g[y1] | clamp_b[y1];
	}
}

uint32_t solo_asic_video_device::vidunit_screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	auto profile = g_profiler.start(PROFILER_VIDEO);

	m_gfx_frame_valid = false;

	uint32_t screen_width = bitmap.width();
	uint32_t screen_height = bitmap.height();
	bool screen_enabled = (m_pot_cntl & POT_FCNTL_EN) && (m_vid_dmacntl & VID_DMACNTL_DMAEN);

	m_vid_cstart = m_vid_nstart;
	m_vid_csize = m_vid_nsize;

	uint32_t active_x_start = std::min(screen_width, (m_pot_draw_hstart + 1)                    & ~1u);
	uint32_t active_x_end   = std::min(screen_width, (m_pot_draw_hstart + m_pot_draw_hsize + 1) & ~1u);
	uint32_t active_words   = (active_x_end - active_x_start) / 2;

	uint32_t line_scale = solo_asic_video_device::vid_line_scale();
	uint32_t line_bytes = m_pot_draw_hsize * BYTES_PER_PIXEL;
	uint32_t skipped_rows = ((line_bytes != 0) ? ((m_vid_draw_nstart - m_vid_nstart) / line_bytes) : 0) * line_scale;
	uint32_t frame_lines = (m_pot_draw_vsize + skipped_rows + (line_scale - 1)) / line_scale;

	uint32_t active_y_start = std::min(screen_height, m_pot_draw_vstart);
	uint32_t active_y_end   = std::min(screen_height, m_pot_draw_vstart + m_pot_draw_vsize);
	bool draw_dma = screen_enabled && (m_vid_nstart != 0x80000000) && (active_y_start < active_y_end);

	const uint32_t *ram = &m_hostram[0];
	uint32_t ram_words = m_hostram.length();
	uint32_t dma_first = m_vid_nstart >> 0x2;
	uint64_t dma_end = (uint64_t)dma_first + ((((uint64_t)std::max(frame_lines, 1u) - 1) * line_bytes) >> 0x2) + active_words;

	m_vid_cline = screen_height - 1;
	if (m_pot_draw_hintline < screen_height)
		solo_asic_video_device::set_video_irq(BUS_INT_VID_POTUNIT, POT_INT_HSYNC, 1);

	const vid_frame_state frame_state = {
		.screen_width   = screen_width,
		.screen_height  = screen_height,
		.screen_enabled = screen_enabled,
		.draw_hstart    = m_pot_draw_hstart,
		.draw_hsize     = m_pot_draw_hsize,
		.draw_vstart    = m_pot_draw_vstart,
		.draw_vsize     = m_pot_draw_vsize,
		.blank_rgb32    = { m_cached_blank_rgb32[0], m_cached_blank_rgb32[1] },
		.nstart         = m_vid_nstart,
		.draw_nstart    = m_vid_draw_nstart,
		.dma_interlaced = (m_vid_dmacntl & VID_DMACNTL_ITRLEN) != 0,
		.progressive    = (m_pot_cntl & POT_FCNTL_PROGRESSIVE) != 0
	};

	if (machine().options().wtvvid_debug())
	{
		std::string summary = util::string_format(
			"SOLO vidUnit enabled=%u dma_active=%u screen=%ux%u viewport=%u,%u %ux%u pot=0x%08x dma=0x%08x start=0x%08x draw_start=0x%08x size=0x%08x line_scale=%u irq=0x%08x/0x%08x%s",
			screen_enabled,
			draw_dma,
			screen_width, screen_height,
			m_pot_draw_hstart, m_pot_draw_vstart,
			m_pot_draw_hsize, m_pot_draw_vsize,
			m_pot_cntl,
			m_vid_dmacntl,
			m_vid_nstart,
			m_vid_draw_nstart,
			m_vid_nsize,
			line_scale,
			m_vid_intstat,
			m_vid_intenable,
			(draw_dma && dma_end > ram_words) ? " DMA outside RAM" : ""
		);

		if (summary != m_video_debug_summary)
		{
			osd_printf_info("wtvvid[frame=%llu]: %s\n",
				uint64_t(screen.frame_number()),
				summary
			);

			m_video_debug_summary = std::move(summary);
		}
	}

	bool can_cache = !draw_dma || (dma_end <= ram_words && (dma_end - dma_first) <= VID_FRAME_CACHE_MAX_WORDS);
	size_t dma_words = draw_dma ? (size_t)(dma_end - dma_first) : 0;

	if (
		can_cache
		&& m_vid_frame_valid
		&& frame_state == m_vid_frame_state
		&& m_vid_frame_snapshot.size() == dma_words
		&& (dma_words == 0 || std::memcmp(&ram[dma_first], m_vid_frame_snapshot.data(), dma_words * sizeof(uint32_t)) == 0)
	)
	{
		m_vid_ccnt = m_vid_frame_ccnt;
		solo_asic_video_device::set_video_irq(BUS_INT_VID_VIDUNIT, VID_INT_DMA, 1);

		return UPDATE_HAS_NOT_CHANGED;
	}

	m_vid_ccnt = m_vid_draw_nstart;

	for (uint32_t y = 0; y < screen_height; y++)
	{
		uint32_t *line = &bitmap.pix(y);

		bool row_is_active = (
			screen_enabled
			&& y >= m_pot_draw_vstart
			&& y < (m_pot_draw_vstart + m_pot_draw_vsize)
		);

		if (row_is_active)
		{
			// Non-active area uses blank color (left)
			solo_asic_video_device::blank_fill(&line, active_x_start, false);

			if (m_vid_nstart != 0x80000000)
			{
				uint32_t frame_line = ((y - m_pot_draw_vstart) + skipped_rows) / line_scale;
				uint32_t line_start = m_vid_nstart + (solo_asic_video_device::vid_buffer_line(frame_line, frame_lines) * line_bytes);
				uint32_t line_first = line_start >> 0x2;

				if ((uint64_t)line_first + active_words <= ram_words)
					solo_asic_video_device::vidunit_draw_line(&ram[line_first], active_words, line + active_x_start);
				else
					std::fill_n(line + active_x_start, active_words * 2, 0x00000000);

				m_vid_ccnt = line_start + (active_words * 4);
			}

			// Non-active area uses blank color (right)
			uint32_t *line_right_ptr = line + active_x_end;
			solo_asic_video_device::blank_fill(&line_right_ptr, (screen_width - active_x_end), false);
		}
		else
		{
			// Whole line isn't active so blank the whole thing
			solo_asic_video_device::blank_fill(&line, screen_width, false);
		}
	}

	m_vid_frame_state = frame_state;
	m_vid_frame_ccnt = m_vid_ccnt;
	m_vid_frame_valid = can_cache;
	if (can_cache)
		m_vid_frame_snapshot.assign(&ram[dma_first], &ram[dma_first] + dma_words);

	solo_asic_video_device::set_video_irq(BUS_INT_VID_VIDUNIT, VID_INT_DMA, 1);

	return 0;
}

uint32_t solo_asic_video_device::screen_update(screen_device &screen, bitmap_rgb32 &bitmap, const rectangle &cliprect)
{
	if (m_pot_cntl & POT_FCNTL_USEGFX)
		return gfxunit_screen_update(screen, bitmap, cliprect);
	else
		return vidunit_screen_update(screen, bitmap, cliprect);
}
