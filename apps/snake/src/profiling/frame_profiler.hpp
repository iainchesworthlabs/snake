// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QQuickWindow;

namespace snake::ui
{

/// Gives Tracy the window's frames (docs/profiling.md, "Frames and the GPU"): a frame mark at each swap, and,
/// on the thread that renders, the time of each frame's synchronisation and rendering and the GPU's time for the last
/// frame that completed, as plots. Nothing is measured while the profiler is not running. The GPU's time needs the
/// scene graph's timestamps, which main.cpp asks for (QSG_RHI_PROFILE) when the profiler starts with the program; a
/// profiler started later from the Developer screen has the CPU times and no GPU time until the next launch.
void profile_frames(QQuickWindow& window);

} // namespace snake::ui
