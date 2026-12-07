#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include "G9Engine.h"

class PreTAudioProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    PreTAudioProcessor();
    ~PreTAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Pre-T"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- presets (usine + utilisateur) et A/B ----
    struct FactoryPreset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<FactoryPreset>& factoryPresets();
    juce::StringArray getUserPresetNames() const;
    void loadFactoryPreset (int index);
    bool loadUserPreset (const juce::String& name);
    void saveUserPreset (const juce::String& name);
    void deleteUserPreset (const juce::String& name);
    juce::String currentPresetName { "Init" };
    void selectAB (int slot);
    void copyAB();                        // copie le slot actif vers l'autre
    int getABSlot() const { return abSlot; }

    // ---- reglages d'interface memorises ----
    int uiWidth = 1000, uiHeight = 520;
    int accentIndex = 0;                  // reglage global (fichier utilisateur), pas dans les presets
    void loadGlobalSettings();
    void saveGlobalSettings() const;

    juce::AudioProcessorValueTreeState apvts;

    // ---- mesures pour l'interface ----
    std::atomic<float> inPeak[2] {}, outPeak[2] {};     // crete lineaire depuis la derniere lecture
    std::atomic<float> inHold { 0.f }, outHold { 0.f };    // crete maximale (lineaire), remise a zero par un clic
    void resetHolds() { inHold = 0.f; outHold = 0.f; }
    std::atomic<float> driveLevelDb { -99.0f };          // niveau a l'entree du circuit, en dB re 0 dBu-interne (voir thresholds)
    std::atomic<float> threshOrange { 6.0f }, threshRed { 12.0f };   // en dB re pleine echelle du circuit
    std::atomic<int> latencyNow { 0 };

    static juce::File userDir();
    void syncLinked();            // recopie les reglages d'un canal sur l'autre quand Link est actif (timer 30 Hz)

private:
    struct ChannelParams { float inp, gain, hpf, drive, out, unused; };
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    g9::Settings settingsFor (int ch) const;
    ChannelParams readCh (int ch) const;
    void run() override;                  // thread de calcul des configurations
    bool computeThresholds (const g9::Settings&);
    void threshLoop();

    // un etat par canal de circuit
    struct Chan
    {
        g9::Circuit circuit;
        std::shared_ptr<const g9::Config> cfg;
        double compGain = 1.0;            // auto gain lineaire
        float ramp = 0.f;                 // fondu apres reinitialisation
    };
    Chan chans[2];
    juce::SpinLock cfgLock;
    std::shared_ptr<const g9::Config> pending[2];
    bool pendingKeep[2] { true, true };
    std::atomic<bool> pendingFlag[2] { false, false };
    std::atomic<bool> restart { false };

    double sampleRateHz = 48000.0;
    int blockSize = 512;
    std::atomic<double> sampleRateAtomic { 48000.0 };
    std::atomic<int> osAtomicDummy { 0 };
    std::vector<float> dryDelay[2];
    int dryPos = 0;
    int currentLatency = -1;
    float bypassFade = 0.f;

    juce::ValueTree abState[2];
    int abSlot = 0;
    juce::WaitableEvent wake;

    struct ThreshThread : juce::Thread
    {
        explicit ThreshThread (PreTAudioProcessor& o) : juce::Thread ("Pre-T thresholds"), owner (o) {}
        void run() override { owner.threshLoop(); }
        PreTAudioProcessor& owner;
    } threshThread { *this };

    struct SyncTimer : juce::Timer
    {
        explicit SyncTimer (PreTAudioProcessor& o) : owner (o) {}
        void timerCallback() override { owner.syncLinked(); }
        PreTAudioProcessor& owner;
    } syncTimer { *this };
    float lastVal[2][5] {};
    bool wasStereo = true, lastLink = false;
};
