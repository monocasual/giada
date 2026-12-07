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

#ifndef GD_SAMPLE_ACTION_EDITOR_H
#define GD_SAMPLE_ACTION_EDITOR_H

#include "src/gui/dialogs/actionEditor/baseActionEditor.h"

namespace giada::v
{
class geSampleActionEditor;
class geVelocityEditor;
class geChoice;
class gdSampleActionEditor : public gdBaseActionEditor
{
public:
	gdSampleActionEditor(const c::actionEditor::Data&, const Model&);

	void rebuild(const c::actionEditor::Data&) override;

	int getActionType() const;

private:
	void rebuildWidgets() override;
	bool canChangeActionType();

	geSampleActionEditor* m_sampleActionEditor;
	geVelocityEditor*     m_velocityEditor;
	geChoice*             m_actionType;
};
} // namespace giada::v

#endif
