// SPDX-License-Identifier: GPL-3.0-or-later
#include "profiling/frame_profiler.hpp"

#include "snake/profiling/control.hpp"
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
    auto steps = std::make_shared<FrameSteps>();
    QQuickWindow* const shown = &window;
    QObject::connect(
        shown, &QQuickWindow::beforeSynchronizing, shown,
        [steps]
        {
            if (profiling::started())
            {
                steps->sync_began = now_ms();
            }
        },
        Qt::DirectConnection);
    QObject::connect(
        shown, &QQuickWindow::afterSynchronizing, shown,
        [steps]
        {
            if (profiling::started() && steps->sync_began > 0)
            {
                SNAKE_PROFILE_PLOT("render: sync ms", now_ms() - steps->sync_began);
            }
        },
        Qt::DirectConnection);
    QObject::connect(
        shown, &QQuickWindow::beforeRendering, shown,
        [steps]
        {
            if (profiling::started())
            {
                steps->render_began = now_ms();
            }
        },
        Qt::DirectConnection);
    QObject::connect(
        shown, &QQuickWindow::afterRendering, shown,
        [steps, shown]
        {
            if (!profiling::started())
            {
                return;
            }
            if (steps->render_began > 0)
            {
                SNAKE_PROFILE_PLOT("render: render ms", now_ms() - steps->render_began);
            }
            // The GPU's time of the last frame that completed (a frame or two behind), in seconds; 0 when the scene
            // graph has no timestamps or the GPU has not finished one yet.
            if (QRhiSwapChain* const chain = shown->swapChain(); chain != nullptr)
            {
                if (QRhiCommandBuffer* const commands = chain->currentFrameCommandBuffer(); commands != nullptr)
                {
                    const double gpu_seconds = commands->lastCompletedGpuTime();
                    if (gpu_seconds > 0)
                    {
                        SNAKE_PROFILE_PLOT("gpu: frame ms", gpu_seconds * 1000.0);
                    }
                }
            }
        },
        Qt::DirectConnection);
    QObject::connect(shown, &QQuickWindow::frameSwapped, shown, [] { SNAKE_PROFILE_FRAME(); }, Qt::DirectConnection);
}

} // namespace snake::ui
