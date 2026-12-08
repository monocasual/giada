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

#include "src/gui/ui.h"

#include "dialogs/actionEditor/baseActionEditor.h"
#include "src/glue/plugin.h"
#include "src/glue/sampleEditor.h"
#include "src/gui/const.h"
#include "src/gui/dialogs/channelRouting.h"
#include "src/gui/dialogs/midiIO/midiInputChannel.h"
#include "src/gui/dialogs/midiIO/midiInputMaster.h"
#include "src/gui/dialogs/midiIO/midiOutputBase.h"
#include "src/gui/dialogs/pluginList.h"
#include "src/gui/dialogs/sampleEditor.h"
#include "src/gui/dialogs/warnings.h"
#include "src/gui/elems/mainWindow/keyboard/keyboard.h"
#include "src/gui/elems/mainWindow/keyboard/track.h"
#include "src/gui/elems/mainWindow/mainInput.h"
#include "src/gui/elems/mainWindow/mainOutput.h"
#include "src/gui/elems/mainWindow/mainTimer.h"
#include "src/gui/updater.h"
#include "src/utils/gui.h"
#include "src/utils/log.h"
#include <FL/Fl.H>
#include <FL/Fl_Tooltip.H>
#include <juce_events/juce_events.h>
#if G_OS_LINUX || G_OS_FREEBSD
#include <X11/Xlib.h> // For XInitThreads
#endif

namespace giada::v
{
ID Ui::getPluginWindowId(ID pluginId)
{
	return WID_FX + pluginId;
}

/* -------------------------------------------------------------------------- */

Ui::Ui()
: onUpdate(nullptr)
, m_updater()
, m_blinker(0)
{
	m_updater.onUpdate = [this]()
	{
		assert(onUpdate != nullptr);
		onUpdate();
	};
}

/* -------------------------------------------------------------------------- */

bool Ui::shouldBlink() const
{
	return m_blinker > BLINK_RATE / 2;
}

/* -------------------------------------------------------------------------- */

float Ui::getScaling() const
{
	// return 1.0;
	return Fl::screen_scale(mainWindow->screen_num());
}

/* -------------------------------------------------------------------------- */

const char* Ui::getI18Text(const std::string& key) const
{
	return m_langMapper.get(key);
}

/* -------------------------------------------------------------------------- */

const std::vector<std::string>& Ui::getLangMapFilesFound() const
{
	return m_langMapper.getMapFilesFound();
}

/* -------------------------------------------------------------------------- */

void Ui::load(const m::Patch& patch)
{
	reset();
	model.load(patch);
	mainWindow->setProjectTitle(patch.name);
}

/* -------------------------------------------------------------------------- */

void Ui::init(const m::Conf& conf, bool isAudioReady)
{
	model.load(conf);

	/* This is of paramount importance on Linux with VST enabled, otherwise many
	plug-ins go nuts and crash hard. It seems that some plug-ins on our Juce-based
	PluginHost use Xlib concurrently. */

#if G_OS_LINUX || G_OS_FREEBSD
	XInitThreads();
#endif

	m_langMapper.init();
	m_langMapper.read(model.langMap);

	mainWindow = std::make_unique<gdMainWindow>(u::gui::getCenterWinBounds(model.mainWindowBounds), "");

	if (Fl::screen_scaling_supported() && model.uiScaling != G_DEFAULT_UI_SCALING)
		Fl::screen_scale(mainWindow->screen_num(), model.uiScaling);

	Fl_Tooltip::color(G_COLOR_GREY_1);
	Fl_Tooltip::textcolor(G_COLOR_LIGHT_2);
	Fl_Tooltip::size(G_GUI_FONT_SIZE_BASE);
	Fl_Tooltip::enable(conf.showTooltips);

	dispatcher.init(*mainWindow, model);
	m_updater.start();

	rebuildStaticWidgets();
	startJuceDispatchLoop();

	if (!isAudioReady)
		v::gdAlert(m_langMapper.get(v::LangMap::MESSAGE_INIT_WRONGSYSTEM));
}

/* -------------------------------------------------------------------------- */

void Ui::reset()
{
	model.projectName = "";
	rebuildStaticWidgets();
	closeAllSubwindows();
	mainWindow->clearKeyboard(); // TODO - rebuild main window should do this too
	rebuildMainWindow();
	mainWindow->setProjectTitle(G_DEFAULT_PATCH_NAME);
}

/* -------------------------------------------------------------------------- */

void Ui::run()
{
	Fl::lock(); // Enable multithreading in FLTK
	m_updater.run();
}

/* -------------------------------------------------------------------------- */

void Ui::shutdown(m::Conf& conf)
{
	model.store(conf);

	mainWindow.reset();

	/* Subwindows are only scheduled for deletion by FLTK. Destroy them now,
	otherwise they keep their shared_ptrs (e.g. plug-ins) alive, which will fuck
	with the proper model cleanup. */

	Fl::do_widget_deletion();

	m_updater.stop();

	stopJuceDispatchLoop();

	u::log::print("[ui] All windows closed\n");
}

/* -------------------------------------------------------------------------- */

void Ui::stopUpdater() { m_updater.stop(); }
void Ui::startUpdater() { m_updater.start(); }

/* -------------------------------------------------------------------------- */

bool Ui::pumpEvent(const Updater::Event& e)
{
	return m_updater.pumpEvent(e);
}

/* -------------------------------------------------------------------------- */

void Ui::refresh()
{
	/* Update dynamic elements inside main window: in and out meters, beat meter
	and each channel. */

	mainWindow->refresh();

	/* Compute timer for blinker. */

	m_blinker = (m_blinker + 1) % BLINK_RATE;

	/* Refresh Sample Editor and Action Editor for dynamic playhead. */

	refreshSampleEditor();
	refreshActionEditor();
}

/* -------------------------------------------------------------------------- */

void Ui::rebuild()
{
	rebuildMainWindow();
	rebuildPluginListWindow();
	rebuildActionEditorWindow();
	rebuildSampleEditorWindow();
	// rebuildSubWindow(WID_CHANNEL_ROUTING);
}

/* -------------------------------------------------------------------------- */

void Ui::rebuildMainWindow()
{
	mainWindow->rebuild(c::main::getMain());
}

/* -------------------------------------------------------------------------- */

void Ui::rebuildPluginListWindow()
{
	auto* w = static_cast<gdPluginList*>(getSubwindow(WID_FX_LIST));
	if (w != nullptr)
		w->rebuild(c::plugin::getPlugins(w->getChannelId()));
}

/* -------------------------------------------------------------------------- */

void Ui::rebuildActionEditorWindow()
{
	auto* w = static_cast<gdBaseActionEditor*>(getSubwindow(WID_ACTION_EDITOR));
	if (w != nullptr)
		w->rebuild(c::actionEditor::getData(w->getChannelId()));
}

/* -------------------------------------------------------------------------- */

void Ui::rebuildSampleEditorWindow()
{
	auto* w = static_cast<gdSampleEditor*>(getSubwindow(WID_SAMPLE_EDITOR));
	if (w != nullptr)
		w->rebuild(c::sampleEditor::getData(w->getChannelId()));
}

/* -------------------------------------------------------------------------- */

void Ui::update()
{
	updateMainWindow();
	updateChannelRoutingWindow();
	updateMidiInputChannelWindow();
	updateMidiInputMasterWindow();
	updateMidiOutputChannelWindow();
	updateSampleEditorWindow();
}

/* -------------------------------------------------------------------------- */

void Ui::updateMainWindow()
{
	mainWindow->update();
}

/* -------------------------------------------------------------------------- */

void Ui::updateChannelRoutingWindow()
{
	auto* w = static_cast<gdChannelRouting*>(getSubwindow(WID_CHANNEL_ROUTING));
	if (w != nullptr)
		w->update();
}

/* -------------------------------------------------------------------------- */

void Ui::updateMidiInputChannelWindow()
{
	auto* w = static_cast<gdMidiInputChannel*>(getSubwindow(WID_MIDI_INPUT));
	if (w != nullptr)
		w->update();
}

/* -------------------------------------------------------------------------- */

void Ui::updateMidiInputMasterWindow()
{
	auto* w = static_cast<gdMidiInputMaster*>(getSubwindow(WID_MIDI_INPUT_MASTER));
	if (w != nullptr)
		w->update();
}

/* -------------------------------------------------------------------------- */

void Ui::updateMidiOutputChannelWindow()
{
	auto* w = static_cast<gdMidiOutputBase*>(getSubwindow(WID_MIDI_OUTPUT));
	if (w != nullptr)
		w->update();
}

/* -------------------------------------------------------------------------- */

void Ui::updateSampleEditorWindow()
{
	auto* w = static_cast<gdSampleEditor*>(getSubwindow(WID_SAMPLE_EDITOR));
	if (w != nullptr)
		w->update();
}

/* -------------------------------------------------------------------------- */

void Ui::refreshSampleEditor()
{
	auto* w = static_cast<gdSampleEditor*>(getSubwindow(WID_SAMPLE_EDITOR));
	if (w != nullptr)
		w->refresh();
}

/* -------------------------------------------------------------------------- */

void Ui::refreshActionEditor()
{
	auto* w = static_cast<gdBaseActionEditor*>(getSubwindow(WID_ACTION_EDITOR));
	if (w != nullptr)
		w->refresh();
}

/* -------------------------------------------------------------------------- */

v::gdWindow* Ui::getSubwindow(ID wid)
{
	return mainWindow->getChild(wid);
}

/* -------------------------------------------------------------------------- */

void Ui::openSubWindow(v::gdWindow* child)
{
	mainWindow->addChild(child);
}

/* -------------------------------------------------------------------------- */

void Ui::closeSubWindow(ID wid)
{
	mainWindow->deleteChild(wid);
}

/* -------------------------------------------------------------------------- */

void Ui::closeAllSubwindows()
{
	mainWindow->deleteChildren();
}

/* -------------------------------------------------------------------------- */

void Ui::closeAllPluginsEditors()
{
	for (const auto& child : mainWindow->getChildren())
		if (child->getId() >= WID_FX)
			mainWindow->deleteChild(child->getId());
}

/* -------------------------------------------------------------------------- */

void Ui::startJuceDispatchLoop()
{
	Fl::add_timeout(G_GUI_REFRESH_RATE, juceDispatchLoop);
}

void Ui::stopJuceDispatchLoop()
{
	Fl::remove_timeout(juceDispatchLoop);
}

/* -------------------------------------------------------------------------- */

void Ui::rebuildStaticWidgets()
{
	// mainWindow->mainInput->rebuild();
	// mainWindow->mainOutput->rebuild();
	// mainWindow->mainTimer->rebuild();
}

/* -------------------------------------------------------------------------- */

void Ui::juceDispatchLoop(void*)
{
	juce::MessageManager* mm = juce::MessageManager::getInstanceWithoutCreating();
	assert(mm != nullptr);
	mm->runDispatchLoopUntil(1);
	Fl::add_timeout(G_GUI_REFRESH_RATE, juceDispatchLoop);
}
} // namespace giada::v
