#include "audiogain.h"
#include "storage/videorecorder.h"

#include <QHash>
#include <QMutex>
#include <algorithm>
#include <atomic>
#include <memory>

extern "C" {
#include <re.h>
#include <rem.h>
#include <baresip.h>
}

namespace {
struct AudioControl {
    std::atomic<int> gain{100};
};
struct AudioDirections {
    std::shared_ptr<AudioControl> mic, speaker;
};

QMutex gainMutex;
QHash<const struct audio *, AudioDirections> gains;

template<typename Base, bool Transmit>
struct GainState {
    Base base{};
    const struct audio *audio = nullptr;
    std::shared_ptr<AudioControl> control;

    static void destroy(void *data)
    {
        auto *state = static_cast<GainState *>(data);
        list_unlink(&state->base.le);
        if (state->audio) {
            QMutexLocker lock(&gainMutex);
            auto found = gains.find(state->audio);
            if (found != gains.end()) {
                auto &control = Transmit ? found->mic : found->speaker;
                if (control == state->control)
                    control.reset();
                if (!found->mic && !found->speaker)
                    gains.erase(found);
            }
        }
        state->~GainState();
    }

    static int allocate(Base **out, void **, const struct aufilt *, struct aufilt_prm *,
                        const struct audio *audio)
    {
        if (*out)
            return 0;
        void *memory = mem_zalloc(sizeof(GainState), destroy);
        if (!memory)
            return ENOMEM;
        auto *state = new (memory) GainState;
        state->audio = audio;
        state->control = std::make_shared<AudioControl>();
        {
            QMutexLocker lock(&gainMutex);
            auto &direction = gains[audio];
            (Transmit ? direction.mic : direction.speaker) = state->control;
        }
        *out = &state->base;
        return 0;
    }

    template<typename Sample>
    static void scale(struct auframe *frame, float gain)
    {
        auto *samples = static_cast<Sample *>(frame->sampv);
        for (size_t index = 0; index < frame->sampc; ++index)
            samples[index] = static_cast<Sample>(samples[index] * gain);
    }

    static int process(Base *base, struct auframe *frame)
    {
        auto *state = reinterpret_cast<GainState *>(base);
        const int gain = state->control->gain.load(std::memory_order_relaxed);
        if (gain == 0)
            auframe_mute(frame);
        else if (gain < 100 && frame->fmt == AUFMT_S16LE)
            scale<int16_t>(frame, gain / 100.f);
        else if (gain < 100 && frame->fmt == AUFMT_FLOAT)
            scale<float>(frame, gain / 100.f);
        VideoRecorder::captureAudio(reinterpret_cast<quintptr>(state->audio), Transmit, *frame);
        return 0;
    }
};

using MicGain = GainState<struct aufilt_enc_st, true>;
using SpeakerGain = GainState<struct aufilt_dec_st, false>;

struct aufilt gainFilter = {};
} // namespace

void AudioGain::start()
{
    gainFilter.name = "bareforqt_gain";
    gainFilter.encupdh = MicGain::allocate;
    gainFilter.ench = MicGain::process;
    gainFilter.decupdh = SpeakerGain::allocate;
    gainFilter.dech = SpeakerGain::process;
    aufilt_register(baresip_aufiltl(), &gainFilter);
}

void AudioGain::stop()
{
    aufilt_unregister(&gainFilter);
}

AudioGain::Levels AudioGain::levels(const struct audio *audio)
{
    QMutexLocker lock(&gainMutex);
    const auto controls = gains.value(audio);
    return {
        controls.mic ? controls.mic->gain.load(std::memory_order_relaxed) : -1,
        controls.speaker ? controls.speaker->gain.load(std::memory_order_relaxed) : -1
    };
}

void AudioGain::set(const struct audio *audio, bool transmit, int percent)
{
    QMutexLocker lock(&gainMutex);
    const auto direction = gains.value(audio);
    const auto control = transmit ? direction.mic : direction.speaker;
    if (control)
        control->gain.store(std::clamp(percent, 0, 100), std::memory_order_relaxed);
}
