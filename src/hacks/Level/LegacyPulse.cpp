#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/modify/AudioEffectsLayer.hpp>
#include <Geode/loader/Log.hpp>


namespace eclipse::hacks::Level {
    class $hack(LegacyPulse) {
        void init() override {
            auto tab = gui::MenuTab::find("tab.level");

            config::setIfEmpty("level.legacypulse", false);
            config::setIfEmpty("level.legacypulse.force_fps", false);
            config::setIfEmpty("level.legacypulse.fps", 60.f);

            tab->addToggle("level.legacypulse")
                ->handleKeybinds()
                ->setDescription("Restore the pulse effect from older versions.")
                ->addOptions([](auto options) {
                    options->addToggle("level.legacypulse.force_fps")
                        ->setDescription("Enable fixed FPS for legacy pulse simulation")
                        ->addOptions([](auto fpsOptions) {
                            fpsOptions->addInputFloat("level.legacypulse.fps", 1.f, FLT_MAX, "%.0f FPS");
                        });
                });
        }

        [[nodiscard]] const char* getId() const override { return "Legacy Pulse"; }
    };

    // main levels (Stereo Madness .. Deadlocked): the game may not keep metering switched on there,
    // so the legacy pulse must not depend on that flag
    static bool inMainLevel() {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_level) return false;
        // main levels, or any level using one of the built-in tracks (Stereo Madness .. Deadlocked):
        // those use the track id, not a Newgrounds/library song id
        return pl->m_level->m_levelType == GJLevelType::Main || pl->m_level->m_songID == 0;
    }

    void updarePulseOldLogic(FMODAudioEngine* self) {
        self->m_system->update();

        bool main = inMainLevel();
        if (main && !self->m_metering) {
            // With the baked pulse data of the built-in tracks removed, the game no longer switches
            // metering on for them. Do what enableMetering() does (it only sets this flag) so the
            // pulse is measured from the music like for every other song.
            self->m_metering = true;
            self->m_pulse1 = 0.1f;
            self->m_pulse2 = 0.1f;
            self->m_pulse3 = 0.f;
            self->m_pulseCounter = 0;
        }

        int dbgChannels = -1;
        float dbgPeak0 = 0.f, dbgPeak1 = 0.f;
        if (self->m_metering != false && self->m_mainDSP) {
            FMOD_DSP_METERING_INFO meteringInfo = {};
            self->m_mainDSP->getMeteringInfo(0x0, &meteringInfo);
            dbgChannels = meteringInfo.numchannels;
            dbgPeak0 = meteringInfo.peaklevel[0];
            dbgPeak1 = meteringInfo.peaklevel[1];

            if (meteringInfo.numchannels == 2) {
                float baseVolume = self->m_musicVolume;
                float leftChannelLevel = meteringInfo.peaklevel[0];
                float rightChannelLevel = meteringInfo.peaklevel[1];

                if (baseVolume > 0.0f) {
                    leftChannelLevel /= baseVolume;
                    rightChannelLevel /= baseVolume;
                }

                float averageLevel = (leftChannelLevel + rightChannelLevel) * 0.5f + 0.1f;
                self->m_pulse1 = averageLevel;

                int* pulseCounter = &self->m_pulseCounter;
                float* previousAverageLevel = &self->m_pulse3;
                float* previousPulseLevel = &self->m_pulse2;

                if ((*pulseCounter < 3) ||
                    (averageLevel < *previousPulseLevel * 1.1f) ||
                    (averageLevel < *previousAverageLevel * 0.95f && *previousAverageLevel * 0.2f < *previousPulseLevel)) {

                    self->m_pulse1 = *previousPulseLevel * 0.93f;
                }
                else {
                    *previousAverageLevel = averageLevel;
                    *pulseCounter = 0;
                    self->m_pulse1 = averageLevel * 1.1f;
                }

                if (self->m_pulse1 <= 0.1f) {
                    *previousAverageLevel = 0.0f;
                }

                (*pulseCounter)++;
                *previousPulseLevel = self->m_pulse1;
            }
        }

        // TEMPORARY diagnostics (about once a second while a level is open)
        static int dbgCounter = 0;
        if (auto pl = PlayLayer::get(); pl && pl->m_level && ++dbgCounter >= 60) {
            dbgCounter = 0;
            geode::log::info(
                "[LegacyPulse debug] main={} levelType={} songID={} metering={} dsp={} channels={} peak={:.3f}/{:.3f} musicVol={:.2f} pulse1={:.3f} pulse2={:.3f} pulse3={:.3f} counter={}",
                main, static_cast<int>(pl->m_level->m_levelType), static_cast<int>(pl->m_level->m_songID),
                self->m_metering, self->m_mainDSP != nullptr, dbgChannels, dbgPeak0, dbgPeak1,
                self->m_musicVolume, self->m_pulse1, self->m_pulse2, self->m_pulse3, self->m_pulseCounter
            );
        }
    }

    REGISTER_HACK(LegacyPulse)

    class $modify(LegacyPulseFMODHook, FMODAudioEngine) {
        ADD_HOOKS_DELEGATE("level.legacypulse");

        void update(float deltaTime) {
            static float accumulatedTime = 0.0f;

            FMODAudioEngine::update(deltaTime);

            bool forceFPS = config::get<"level.legacypulse.force_fps", bool>();

            if (forceFPS) {
                float fixedTimestep = 1.0f / config::get<double>("level.legacypulse.fps", 60.f);

                accumulatedTime += deltaTime;
                while (accumulatedTime >= fixedTimestep) {
                    updarePulseOldLogic(this);
                    accumulatedTime -= fixedTimestep;
                }
            }
            else {
                updarePulseOldLogic(this);
                accumulatedTime = 0.0f;
            }
        }
    };

    // The built-in tracks (Stereo Madness - Deadlocked) do not use the measured pulse: the game spawns an
    // AudioEffectsLayer from baked beat data and reads its audio scale instead. While Legacy Pulse is on we
    // keep that layer alive but drive its scale from the legacy pulse value measured from the audio.
    class $modify(LegacyPulseAudioLayerHook, AudioEffectsLayer) {
        ADD_HOOKS_DELEGATE("level.legacypulse");

        void driveFromLegacy() {
            auto engine = FMODAudioEngine::sharedEngine();
            if (!engine) return;
            this->stopActionByTag(0);
            m_goingDown = false;
            float v = engine->m_pulse1;
            if (v < 0.f) v = 0.f;
            if (v > 1.1f) v = 1.1f;
            m_audioScale = v;
        }

        void audioStep(float dt) {
            AudioEffectsLayer::audioStep(dt);
            this->driveFromLegacy();
            static int dbg = 0;
            if (++dbg >= 60) {
                dbg = 0;
                geode::log::info("[LegacyPulse debug] audioStep hook scale={:.3f}", m_audioScale);
            }
        }

        void updateTweenAction(float value, char const* key) {
            AudioEffectsLayer::updateTweenAction(value, key);
            this->driveFromLegacy();
        }
    };
}
