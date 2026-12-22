// SPDX-License-Identifier: GPL-3.0-or-later
#include "profiling/frame_profiler.hpp"

#include "snake/profiling/zones.hpp"

#include <rhi/qrhi.h>

#include <QObject>
#include <QQuickWindow>
#include <chrono>
#include <memory>

namespace snake::ui
{

namespace
{

/// When the steps of the frame that is being made began, in milliseconds. Only the thread that renders touches it.
struct FrameSteps
{
    double sync_began = 0;
    double render_began = 0;
};

double now_ms()
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

void profile_frames(QQuickWindow& window)
{
    // The clock is read whether or not the profiler runs: it costs nothing next to a frame, and the plots ask by
    // themselves whether anyone is recording.
    auto steps = std::make_shared<FrameSteps>();
    QQuickWindow* const shown = &window;
    QObject::connect(
        shown, &QQuickWindow::beforeSynchronizing, shown, [steps] { steps->sync_began = now_ms(); },
        Qt::DirectConnection);
    QObject::connect(
        shown, &QQuickWindow::afterSynchronizing, shown,
        [steps] { SNAKE_PROFILE_PLOT("render: sync ms", now_ms() - steps->sync_began); }, Qt::DirectConnection);
    QObject::connect(
        shown, &QQuickWindow::beforeRendering, shown, [steps] { steps->render_began = now_ms(); },
        Qt::DirectConnection);
    QObject::connect(
        shown, &QQuickWindow::afterRendering, shown,
        [steps, shown]
        {
            SNAKE_PROFILE_PLOT("render: render ms", now_ms() - steps->render_began);
            // The GPU's time of the last frame that completed (a frame or two behind), in seconds; 0 when the scene
            // graph has no timestamps or the GPU has not finished one yet.
            QRhiSwapChain* const chain = shown->swapChain();
            QRhiCommandBuffer* const commands = chain != nullptr ? chain->currentFrameCommandBuffer() : nullptr;
            const double gpu_seconds = commands != nullptr ? commands->lastCompletedGpuTime() : 0.0;
            if (gpu_seconds > 0)
            {
                SNAKE_PROFILE_PLOT("gpu: frame ms", gpu_seconds * 1000.0);
            }
        },
        Qt::DirectConnection);
    QObject::connect(shown, &QQuickWindow::frameSwapped, shown, [] { SNAKE_PROFILE_FRAME(); }, Qt::DirectConnection);
}

} // namespace snake::ui
