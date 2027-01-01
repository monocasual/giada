/* -----------------------------------------------------------------------------
 *
 * Giada - Your Hardcore Loopmachine
 *
 * -----------------------------------------------------------------------------
 *
 * Copyright (C) 2010-2026 Giovanni A. Zuliani | Monocasual Laboratories
 *
 * This file is part of Giada - Your Hardcore Loopmachine.
 *
 * Giada - Your Hardcore Loopmachine is free software: you can
 * redistribute it and/or modify it under the terms of the GNU General
 * Public License as published by the Free Software Foundation, either
 * version 3 of the License, or (at your option) any later version.
 *
 * Giada - Your Hardcore Loopmachine is distributed in the hope that it
 * will be useful, but WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Giada - Your Hardcore Loopmachine. If not, see
 * <http://www.gnu.org/licenses/>.
 *
 * -------------------------------------------------------------------------- */

#include "src/gui/elems/mainWindow/keyboard/sampleChannel.h"
#include "src/glue/channel.h"
#include "src/glue/io.h"
#include "src/glue/layout.h"
#include "src/gui/elems/basics/dial.h"
#include "src/gui/elems/basics/imageButton.h"
#include "src/gui/elems/basics/menu.h"
#include "src/gui/elems/mainWindow/keyboard/channelLength.h"
#include "src/gui/elems/mainWindow/keyboard/channelProgress.h"
#include "src/gui/elems/mainWindow/keyboard/sampleChannelButton.h"
#include "src/gui/elems/mainWindow/keyboard/sampleChannelMode.h"
#include "src/gui/elems/midiActivity.h"
#include "src/gui/graphics.h"
#include "src/gui/ui.h"
#include "src/utils/gui.h"
#include <fmt/core.h>
#include <fmt/format.h>

extern giada::v::Ui* g_ui;

namespace giada::v
{
namespace
{
enum class Menu
{
	INPUT_MONITOR = 1,
	OVERDUB_PROTECTION,
	LOAD_SAMPLE,
	SETUP_KEYBOARD_INPUT,
	SETUP_MIDI_INPUT,
	SETUP_MIDI_OUTPUT,
	EDIT_ROUTING,
	EDIT_SAMPLE,
	EDIT_ACTIONS,
	SET_LENGTH_THIS_SCENE,
	SET_LENGTH_ALL_SCENES,
	CLEAR_ACTIONS_THIS_SCENE,
	CLEAR_ACTIONS_ALL_SCENES,
	RENAME_CHANNEL_THIS_SCENE,
	RENAME_CHANNEL_ALL_SCENES,
	CLONE_CHANNEL,
	COPY_CHANNEL_TO_SCENE_0,
	COPY_CHANNEL_TO_SCENE_1,
	COPY_CHANNEL_TO_SCENE_2,
	COPY_CHANNEL_TO_SCENE_3,
	COPY_CHANNEL_TO_SCENE_4,
	COPY_CHANNEL_TO_SCENE_5,
	COPY_CHANNEL_TO_SCENE_6,
	COPY_CHANNEL_TO_SCENE_7,
	FREE_CHANNEL_THIS_SCENE,
	FREE_CHANNEL_ALL_SCENES,
	DELETE_CHANNEL
};
} // namespace

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

geSampleChannel::geSampleChannel(int X, int Y, int W, int H, const c::channel::Channel& c)
: geChannel(X, Y, W, H, c)
{
	m_controls = new geFlex(Direction::HORIZONTAL, G_GUI_INNER_MARGIN);
	{
		playButton     = new geImageButton(graphics::channelPlayOff, graphics::channelPlayOn);
		arm            = new geImageButton(graphics::armOff, graphics::armOn, graphics::armDisabled);
		progress       = new geChannelProgress(0, 0, 0, 0, m_channel);
		mainButton     = new geSampleChannelButton(m_channel);
		midiActivity   = new geMidiActivity();
		readActionsBtn = new geImageButton(graphics::readActionOff, graphics::readActionOn, graphics::readActionDisabled);
		modeBox        = new geSampleChannelMode(0, 0, 0, 0, m_channel);
		mute           = new geImageButton(graphics::muteOff, graphics::muteOn);
		solo           = new geImageButton(graphics::soloOff, graphics::soloOn);
		fx             = new geImageButton(graphics::fxOff, graphics::fxOn);
		vol            = new geDial(0, 0, 0, 0);

		m_controls->addWidget(playButton, G_GUI_UNIT);
		m_controls->addWidget(arm, G_GUI_UNIT);
		m_controls->addWidget(progress, G_GUI_UNIT);
		m_controls->addWidget(mainButton);
		m_controls->addWidget(midiActivity, 10);
		m_controls->addWidget(readActionsBtn, G_GUI_UNIT);
		m_controls->addWidget(modeBox, G_GUI_UNIT);
		m_controls->addWidget(mute, G_GUI_UNIT);
		m_controls->addWidget(solo, G_GUI_UNIT);
		m_controls->addWidget(fx, G_GUI_UNIT);
		m_controls->addWidget(vol, G_GUI_UNIT);
		m_controls->end();
	}

	m_lengthBar = new geChannelLength(m_channel);

	addWidget(m_controls);
	addWidget(m_lengthBar, geChannelLength::HEIGHT);
	end();

	playButton->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_PLAY));
	arm->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_ARM));
	progress->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_STATUS));
	midiActivity->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_MIDIACTIVITY));
	readActionsBtn->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_READACTIONS));
	modeBox->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_MODEBOX));
	mute->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_MUTE));
	solo->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_SOLO));
	fx->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_FX));
	vol->copy_tooltip(g_ui->getI18Text(LangMap::MAIN_CHANNEL_LABEL_VOLUME));

	fx->forceValue(!m_channel.plugins.empty());
	fx->onClick = [this]()
	{
		c::layout::openChannelPluginListWindow(m_channel.id);
	};

	playButton->when(FL_WHEN_CHANGED); // On keypress && on keyrelease
	playButton->onClick = [this]()
	{
		g_ui->dispatcher.dispatchTouch(*this, playButton->getValue());
	};

	arm->setToggleable(true);
	arm->onClick = [this]()
	{
		c::channel::toggleArmChannel(m_channel.id, Thread::MAIN);
	};

	mute->setToggleable(true);
	mute->onClick = [this]()
	{
		c::channel::toggleMuteChannel(m_channel.id, Thread::MAIN);
	};

	solo->setToggleable(true);
	solo->onClick = [this]()
	{
		c::channel::toggleSoloChannel(m_channel.id, Thread::MAIN);
	};

	mainButton->onClick = [this]()
	{ openMenu(); };

	readActionsBtn->setToggleable(true);
	readActionsBtn->onClick = [this]()
	{ readActions(); };

	vol->value(m_channel.volume);
	vol->callback(cb_changeVol, (void*)this);

	size(w(), h()); // Force responsiveness
}

/* -------------------------------------------------------------------------- */

int geSampleChannel::getMinimumHeight() const { return G_GUI_UNIT + G_GUI_INNER_MARGIN + geChannelLength::HEIGHT; }

/* -------------------------------------------------------------------------- */

void geSampleChannel::openMenu()
{
	/* If you're recording (input or actions) no menu is allowed; you can't do
	anything, especially deallocate the channel. */

	if (m_channel.isRecordingActions || m_channel.isRecordingInput)
		return;

	geMenu menu;

	menu.addItem(ID{Menu::INPUT_MONITOR}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_INPUTMONITOR),
	    FL_MENU_TOGGLE | (m_channel.sampleChannel->inputMonitor ? FL_MENU_VALUE : 0));
	menu.addItem(ID{Menu::OVERDUB_PROTECTION}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_OVERDUBPROTECTION),
	    FL_MENU_TOGGLE | FL_MENU_DIVIDER | (m_channel.sampleChannel->overdubProtection ? FL_MENU_VALUE : 0));
	menu.addItem(ID{Menu::LOAD_SAMPLE}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_LOADSAMPLE));
	menu.addItem(ID{Menu::SETUP_KEYBOARD_INPUT}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_KEYBOARDINPUT));
	menu.addItem(ID{Menu::SETUP_MIDI_INPUT}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_MIDIINPUT));
	menu.addItem(ID{Menu::SETUP_MIDI_OUTPUT}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_MIDIOUTPUT));
	menu.addItem(ID{Menu::EDIT_ROUTING}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_EDITROUTING));
	menu.addItem(ID{Menu::EDIT_SAMPLE}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_EDITSAMPLE));
	menu.addItem(ID{Menu::EDIT_ACTIONS}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_EDITACTIONS));

	geMenu setLengthSubMenu;
	setLengthSubMenu.addItem(ID{Menu::SET_LENGTH_THIS_SCENE}, "This scene");
	setLengthSubMenu.addItem(ID{Menu::SET_LENGTH_ALL_SCENES}, "All scenes");
	menu.addSubMenu("Set length", setLengthSubMenu);

	geMenu clearActionsSubMenu;
	clearActionsSubMenu.addItem(ID{Menu::CLEAR_ACTIONS_THIS_SCENE}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_CLEARACTIONS_THISSCENE));
	clearActionsSubMenu.addItem(ID{Menu::CLEAR_ACTIONS_ALL_SCENES}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_CLEARACTIONS_ALLSCENES));
	menu.addSubMenu(g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_CLEARACTIONS), clearActionsSubMenu);

	geMenu renameChannelSubMenu;
	renameChannelSubMenu.addItem(ID{Menu::RENAME_CHANNEL_THIS_SCENE}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_RENAME_THISSCENE));
	renameChannelSubMenu.addItem(ID{Menu::RENAME_CHANNEL_ALL_SCENES}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_RENAME_ALLSCENES));
	menu.addSubMenu(g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_RENAME), renameChannelSubMenu);

	menu.addItem(ID{Menu::CLONE_CHANNEL}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_CLONE));

	geMenu copySceneSubMenu;
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_0}, fmt::format("{} 1", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_1}, fmt::format("{} 2", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_2}, fmt::format("{} 3", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_3}, fmt::format("{} 4", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_4}, fmt::format("{} 5", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_5}, fmt::format("{} 6", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_6}, fmt::format("{} 7", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	copySceneSubMenu.addItem(ID{Menu::COPY_CHANNEL_TO_SCENE_7}, fmt::format("{} 8", g_ui->getI18Text(LangMap::COMMON_SCENE)));
	menu.addSubMenu(g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_COPYTOSCENE), copySceneSubMenu);

	geMenu freeChannelSubMenu;
	freeChannelSubMenu.addItem(ID{Menu::FREE_CHANNEL_THIS_SCENE}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_FREETHISSCENE));
	freeChannelSubMenu.addItem(ID{Menu::FREE_CHANNEL_ALL_SCENES}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_FREEALLSCENES));
	menu.addSubMenu(g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_FREE), freeChannelSubMenu);

	menu.addItem(ID{Menu::DELETE_CHANNEL}, g_ui->getI18Text(LangMap::MAIN_CHANNEL_MENU_DELETE));

	if (!m_channel.sampleChannel->waveId.isValid())
	{
		menu.setEnabled(ID{Menu::EDIT_SAMPLE}, false);
		menu.setEnabled(ID{Menu::RENAME_CHANNEL_THIS_SCENE}, false);
		menu.setEnabled(ID{Menu::RENAME_CHANNEL_ALL_SCENES}, false);
		menu.setEnabled(ID{Menu::FREE_CHANNEL_THIS_SCENE}, false);
		menu.setEnabled(ID{Menu::FREE_CHANNEL_ALL_SCENES}, false);
	}

	if (!m_channel.hasActions)
	{
		menu.setEnabled(ID{Menu::CLEAR_ACTIONS_ALL_SCENES}, false);
		menu.setEnabled(ID{Menu::CLEAR_ACTIONS_THIS_SCENE}, false);
	}

	menu.onSelect = [&channel = m_channel](ID id)
	{
		if (id == Menu::INPUT_MONITOR)
			c::channel::setInputMonitor(channel.id, !channel.sampleChannel->inputMonitor);
		else if (id == Menu::OVERDUB_PROTECTION)
			c::channel::setOverdubProtection(channel.id, !channel.sampleChannel->overdubProtection);
		else if (id == Menu::LOAD_SAMPLE)
			c::layout::openBrowserForSampleLoad(channel.id);
		else if (id == Menu::SETUP_KEYBOARD_INPUT)
			c::layout::openKeyGrabberWindow(channel.key, [channelId = channel.id](int key)
			{
				return c::io::channel_setKey(channelId, key);
			});
		else if (id == Menu::SETUP_MIDI_INPUT)
			c::layout::openChannelMidiInputWindow(channel.id);
		else if (id == Menu::SETUP_MIDI_OUTPUT)
			c::layout::openSampleChannelMidiOutputWindow(channel.id);
		else if (id == Menu::EDIT_ROUTING)
			c::layout::openChannelRoutingWindow(channel.id);
		else if (id == Menu::EDIT_SAMPLE)
			c::layout::openSampleEditor(channel.id);
		else if (id == Menu::EDIT_ACTIONS)
			c::layout::openSampleActionEditor(channel.id);
		else if (id == Menu::SET_LENGTH_THIS_SCENE)
			c::layout::openChannelLengthWindow(channel, /*allScenes=*/false);
		else if (id == Menu::SET_LENGTH_ALL_SCENES)
			c::layout::openChannelLengthWindow(channel, /*allScenes=*/true);
		else if (id == Menu::CLEAR_ACTIONS_THIS_SCENE)
			c::channel::clearAllActions(channel.id, /*allScenes=*/false);
		else if (id == Menu::CLEAR_ACTIONS_ALL_SCENES)
			c::channel::clearAllActions(channel.id, /*allScenes=*/true);
		else if (id == Menu::CLONE_CHANNEL)
			c::channel::cloneChannel(channel.id);
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_0)
			c::channel::copyChannelToScene(channel.id, Scene{0});
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_1)
			c::channel::copyChannelToScene(channel.id, Scene{1});
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_2)
			c::channel::copyChannelToScene(channel.id, Scene{2});
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_3)
			c::channel::copyChannelToScene(channel.id, Scene{3});
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_4)
			c::channel::copyChannelToScene(channel.id, Scene{4});
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_5)
			c::channel::copyChannelToScene(channel.id, Scene{5});
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_6)
			c::channel::copyChannelToScene(channel.id, Scene{6});
		else if (id == Menu::COPY_CHANNEL_TO_SCENE_7)
			c::channel::copyChannelToScene(channel.id, Scene{7});
		else if (id == Menu::RENAME_CHANNEL_THIS_SCENE)
			c::layout::openRenameChannelWindow(channel, /*allScenes=*/false);
		else if (id == Menu::RENAME_CHANNEL_ALL_SCENES)
			c::layout::openRenameChannelWindow(channel, /*allScenes=*/true);
		else if (id == Menu::FREE_CHANNEL_THIS_SCENE)
			c::channel::freeChannel(channel.id, /*allScenes=*/false);
		else if (id == Menu::FREE_CHANNEL_ALL_SCENES)
			c::channel::freeChannel(channel.id, /*allScenes=*/true);
		else if (id == Menu::DELETE_CHANNEL)
			c::channel::deleteChannel(channel.id);
	};

	menu.popup();
}

/* -------------------------------------------------------------------------- */

void geSampleChannel::readActions()
{
	if (Fl::event_shift())
		c::channel::killReadActionsChannel(m_channel.id, Thread::MAIN);
	else
		c::channel::toggleReadActionsChannel(m_channel.id, Thread::MAIN);
}

/* -------------------------------------------------------------------------- */

void geSampleChannel::refresh()
{
	geChannel::refresh();

	readActionsBtn->setValue(m_channel.getReadActions());
	progress->redraw();
}

/* -------------------------------------------------------------------------- */

void geSampleChannel::update()
{
	geChannel::update();

	mainButton->update();
	readActionsBtn->setValue(m_channel.getReadActions());

	u::gui::setActive(readActionsBtn, m_channel.hasActions);
	u::gui::setActive(arm, m_channel.sampleChannel->canBeArmed);
}

/* -------------------------------------------------------------------------- */

void geSampleChannel::resize(int X, int Y, int W, int H)
{
	geChannel::resize(X, Y, W, H);

	progress->hide();
	arm->hide();
	modeBox->hide();
	readActionsBtn->hide();
	fx->hide();

	if (w() > BREAK_MINI)
		arm->show();
	if (w() > BREAK_SMALL)
	{
		progress->show();
		fx->show();
	}
	if (w() > BREAK_MEDIUM)
		modeBox->show();
	if (w() > BREAK_LARGE)
		readActionsBtn->show();

	layoutControls();

	const Fl_Widget* controls = m_controls;
	const int        ny       = controls->y() + (controls->h() / 2) - (G_GUI_UNIT / 2);
	modeBox->resize(modeBox->x(), ny, G_GUI_UNIT, G_GUI_UNIT);
	readActionsBtn->resize(readActionsBtn->x(), ny, G_GUI_UNIT, G_GUI_UNIT);
}
} // namespace giada::v
