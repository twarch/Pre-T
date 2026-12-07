#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
const juce::StringArray kModeNames { "Stereo", "L/R", "M/S" };
const juce::StringArray kModelNames { "Neutral", "Faithful", "Classic" };
const juce::StringArray kTr1Names { "OEP A262A3E", "Lundahl LL1528" };
const juce::StringArray kTr2Names { "OEP A262A2E", "Lundahl LL5402" };
const juce::StringArray kOsNames { "1x", "2x", "4x" };
const juce::StringArray kQualityNames { "Max", "Normal", "Eco" };
const juce::StringArray kInpNames { "Mic", "Line" };
const juce::StringArray kHpfNames { "Off", "80 Hz", "160 Hz" };
inline juce::String ch (const char* base, int c) { return juce::String (base) + juce::String (c); }
}

juce::File PreTAudioProcessor::userDir()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Gaetan").getChildFile ("Pre-T");
}

APVTS::ParameterLayout PreTAudioProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout l;
    auto flt = [] (const char* id, const char* name, NormalisableRange<float> r, float def)
    { return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def); };
    auto cho = [] (const char* id, const char* name, const StringArray& a, int def)
    { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, a, def); };

    l.add (cho ("mode", "Mode", kModeNames, 0));
    l.add (cho ("model", "Model", kModelNames, 0));
    l.add (cho ("tr1", "Input transformer", kTr1Names, 1));
    l.add (cho ("tr2", "Output transformer", kTr2Names, 1));
    l.add (cho ("os", "Oversampling", kOsNames, 1));
    l.add (cho ("quality", "Quality", kQualityNames, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "auto", 1 }, "Auto gain", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "phase", 1 }, "Polarity invert", false));
    NormalisableRange<float> zsR (50.f, 2000.f, 1.f); zsR.setSkewForCentre (300.f);
    NormalisableRange<float> zlR (600.f, 100000.f, 1.f); zlR.setSkewForCentre (8000.f);
    l.add (flt ("zs", "Source impedance", zsR, 100.f));
    l.add (flt ("zl", "Load impedance", zlR, 10000.f));
    NormalisableRange<float> lR (0.5f, 8.f, 0.01f); lR.setSkewForCentre (2.f);
    l.add (flt ("l1", "Input inductance", lR, 1.f));
    l.add (flt ("l2", "Output inductance", lR, 1.f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "link", 1 }, "Link channels", true));
    for (int c = 0; c < 2; ++c)
    {
        const String sfx = c == 0 ? "" : " R";
        l.add (cho (ch ("inp", c).toRawUTF8(), ("Input" + sfx).toRawUTF8(), kInpNames, 1));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { ch ("gain", c), 1 }, "Gain" + sfx, NormalisableRange<float> (1.f, 11.f, 1.f), 7.f));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { ch ("hpf", c), 1 }, "Low cut" + sfx, kHpfNames, 0));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { ch ("drive", c), 1 }, "Drive" + sfx, NormalisableRange<float> (-12.f, 24.f, 0.1f), 0.f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { ch ("out", c), 1 }, "Output" + sfx, NormalisableRange<float> (0.f, 10.f, 0.1f), 5.f));
    }
    return l;
}

PreTAudioProcessor::PreTAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Pre-T config"),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    loadGlobalSettings();
    abState[0] = apvts.copyState();
    abState[1] = apvts.copyState();
    for (auto& d : dryDelay) d.assign (256, 0.f);
    startThread (juce::Thread::Priority::normal);
    threshThread.startThread (juce::Thread::Priority::low);
    syncTimer.startTimerHz (30);
}

PreTAudioProcessor::~PreTAudioProcessor()
{
    syncTimer.stopTimer();
    threshThread.signalThreadShouldExit();
    signalThreadShouldExit();
    wake.signal();
    threshThread.stopThread (5000);
    stopThread (3000);
}

bool PreTAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && o == l.getMainInputChannelSet();
}

PreTAudioProcessor::ChannelParams PreTAudioProcessor::readCh (int c) const
{
    auto g = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    return { g (ch ("inp", c)), g (ch ("gain", c)), g (ch ("hpf", c)), g (ch ("drive", c)), g (ch ("out", c)), 0.f };
}

g9::Settings PreTAudioProcessor::settingsFor (int c) const
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const int src = ((int) g ("mode") == 0) ? 0 : c;
    const auto p = readCh (src);
    g9::Settings s;
    s.mode = (int) p.inp;
    s.gpos = juce::jlimit (1, 11, (int) std::lround (p.gain));
    s.hpf = (int) p.hpf;
    s.pot = p.out;
    s.tr1 = (int) g ("tr1"); s.tr2 = (int) g ("tr2");
    s.model = (int) g ("model");
    s.zs = g ("zs"); s.zl = g ("zl"); s.l1 = g ("l1"); s.l2 = g ("l2");
    s.quality = (int) g ("quality");
    s.os = 1 << (int) g ("os");
    s.sampleRate = sampleRateAtomic.load();
    return s;
}

void PreTAudioProcessor::prepareToPlay (double sr, int bs)
{
    sampleRateHz = sr; blockSize = bs;
    sampleRateAtomic = sr;
    for (auto& d : dryDelay) std::fill (d.begin(), d.end(), 0.f);
    dryPos = 0;
    for (auto& c : chans) { c.cfg.reset(); c.ramp = 0.f; }
    for (auto& f : pendingFlag) f = false;
    restart = true;
    wake.signal();
    // premiere configuration : calculee ici (hors temps reel) pour etre prete des le premier bloc
    for (int c = 0; c < 2; ++c)
    {
        auto cfg = g9::buildConfig (settingsFor (c));
        chans[c].cfg = cfg;
        chans[c].circuit.setConfig (cfg, false);
        chans[c].ramp = 0.f;
    }
}

bool PreTAudioProcessor::computeThresholds (const g9::Settings& sIn)
{
    g9::Settings s = sIn; s.os = 1; s.quality = 1;
    auto cfg = g9::buildConfig (s, false);
    const double sr = s.sampleRate;
    const int per = (int) std::lround (sr / 100.0);
    const int warm = (int) (0.3 * sr), meas = per * 10;
    const double kin = 0.7746 * std::sqrt (2.0) * std::pow (10.0, 18.0 / 20.0);
    double prevDb = 0, prevThd = 0; double orange = -1e9, red = -1e9; bool haveO = false, haveR = false;
    for (int lv = -24; lv <= 18; lv += 3)
    {
        auto cur = settingsFor (0); cur.pot = 5.0; cur.os = 1; cur.quality = 1;
        if (threshThread.threadShouldExit() || cur != sIn) return false;
        g9::Circuit c; c.setConfig (cfg, false);
        const double amp = std::pow (10.0, lv / 20.0) * kin;
        double re[6] = {}, im[6] = {};
        for (int n = 0; n < warm + meas; ++n)
        {
            const double ph = 2.0 * M_PI * 100.0 * n / sr;
            const double y = c.process (amp * std::sin (ph));
            if (n >= warm)
            {
                const int m = n - warm;
                const double w = 0.5 - 0.5 * std::cos (2.0 * M_PI * m / meas);
                for (int h = 1; h <= 5; ++h) { re[h] += w * y * std::cos (h * ph); im[h] += w * y * std::sin (h * ph); }
            }
        }
        double hs = 0;
        for (int h = 2; h <= 5; ++h) hs += re[h] * re[h] + im[h] * im[h];
        const double fund = std::sqrt (re[1] * re[1] + im[1] * im[1]) + 1e-30;
        const double thd = std::sqrt (hs) / fund;
        auto cross = [&] (double lim, bool& have, double& out)
        {
            if (! have && thd > lim)
            {
                have = true;
                out = (lv == -24 || prevThd >= lim) ? (double) lv : prevDb + 3.0 * (lim - prevThd) / (thd - prevThd);
            }
        };
        cross (0.03, haveO, orange);
        cross (0.10, haveR, red);
        prevDb = lv; prevThd = thd;
    }
    if (! haveO) orange = 18.0;
    if (! haveR) red = std::max (orange + 3.0, 21.0);
    threshOrange = (float) orange; threshRed = (float) red;
    return true;
}

void PreTAudioProcessor::threshLoop()
{
    g9::Settings lastT; bool haveT = false;
    while (! threshThread.threadShouldExit())
    {
        threshThread.wait (100);
        if (threshThread.threadShouldExit()) break;
        auto st = settingsFor (0); st.pot = 5.0; st.os = 1; st.quality = 1;
        if (! haveT || st != lastT) { if (computeThresholds (st)) { lastT = st; haveT = true; } }
    }
}

void PreTAudioProcessor::run()
{
    g9::Settings last[2]; bool have[2] = { false, false };
    while (! threadShouldExit())
    {
        wake.wait (15);
        if (threadShouldExit()) break;
        if (restart.exchange (false)) { have[0] = have[1] = false; }
        for (int c = 0; c < 2; ++c)
        {
            const auto s = settingsFor (c);
            if (have[c] && s == last[c]) continue;
            const bool keep = have[c] && s.sameTopology (last[c]);
            auto cfg = g9::buildConfig (s);
            if (! cfg->ok) { last[c] = s; have[c] = true; continue; }
            {
                const juce::SpinLock::ScopedLockType sl (cfgLock);
                pending[c] = cfg; pendingKeep[c] = keep; pendingFlag[c] = true;
            }
            last[c] = s; have[c] = true;
        }
    }
}

void PreTAudioProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    const int nch = std::min (2, buf.getNumChannels());
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    // nouvelles configurations
    {
        const juce::SpinLock::ScopedTryLockType tl (cfgLock);
        if (tl.isLocked())
            for (int c = 0; c < 2; ++c)
                if (pendingFlag[c].exchange (false))
                {
                    chans[c].cfg = pending[c];
                    chans[c].circuit.setConfig (pending[c], pendingKeep[c]);
                    if (! pendingKeep[c]) chans[c].ramp = 0.f;
                }
    }
    if (! chans[0].cfg || ! chans[1].cfg) return;

    const int os = chans[0].cfg->st.os;
    const int lat = g9::Circuit::latencySamples (os);
    if (lat != currentLatency) { currentLatency = lat; setLatencySamples (lat); latencyNow = lat; }

    const int mode = (int) g ("mode");
    const bool bypass = g ("bypass") > 0.5f, autoG = g ("auto") > 0.5f;
    const double kin = 0.7746 * std::sqrt (2.0) * std::pow (10.0, 18.0 / 20.0);
    const double kout = 0.7746 * std::sqrt (2.0) * std::pow (10.0, 18.0 / 20.0);
    const int nUsed = (mode == 0) ? nch : nch;
    ChannelParams cp[2];
    double driveLin[2], comp[2];
    for (int c = 0; c < 2; ++c)
    {
        cp[c] = readCh (mode == 0 ? 0 : c);
        driveLin[c] = std::pow (10.0, cp[c].drive / 20.0);
        comp[c] = autoG ? std::pow (10.0, -chans[c].cfg->gainDb1kPot5 / 20.0) : 1.0;
    }
    // polarite absolue conservee par defaut (comme le JSFX) ; O = on inverse
    const double pol = g ("phase") > 0.5f ? 1.0 : -1.0;
    const float bTarget = bypass ? 1.f : 0.f;
    const float bStep = (float) (1.0 / (0.01 * sampleRateHz));
    float* d[2] = { buf.getWritePointer (0), nch > 1 ? buf.getWritePointer (1) : nullptr };
    float pin[2] = { 0, 0 }, pout[2] = { 0, 0 }, dpeak = 0;
    const int ringMask = 255;

    for (int i = 0; i < n; ++i)
    {
        double x[2] = { d[0][i], d[1] ? d[1][i] : d[0][i] };
        const double dry[2] = { x[0], x[1] };
        pin[0] = std::max (pin[0], (float) std::abs (x[0])); pin[1] = std::max (pin[1], (float) std::abs (x[1]));
        if (mode == 2) { const double m = 0.5 * (x[0] + x[1]), s = 0.5 * (x[0] - x[1]); x[0] = m; x[1] = s; }
        double y[2];
        for (int c = 0; c < nUsed; ++c)
        {
            auto& ch_ = chans[c];
            const double v = x[c] * driveLin[c];
            if (c == 0) dpeak = std::max (dpeak, (float) std::abs (v));
            y[c] = ch_.circuit.process (v * kin) / kout / driveLin[c] * comp[c];
            if (ch_.ramp < 1.f) { ch_.ramp = std::min (1.f, ch_.ramp + 1.f / 1024.f); y[c] *= ch_.ramp; }
        }
        if (nUsed < 2) y[1] = y[0];
        if (mode == 2) { const double l = y[0] + y[1], r = y[0] - y[1]; y[0] = l; y[1] = r; }
        y[0] *= pol; y[1] *= pol;

        // reference seche retardee de la latence (bypass sans decalage)
        float dd[2];
        for (int c = 0; c < 2; ++c)
        {
            dryDelay[c][(size_t) (dryPos & ringMask)] = (float) dry[c];
            dd[c] = dryDelay[c][(size_t) ((dryPos - lat) & ringMask)];
        }
        ++dryPos;
        if (bypassFade < bTarget) bypassFade = std::min (bTarget, bypassFade + bStep);
        else if (bypassFade > bTarget) bypassFade = std::max (bTarget, bypassFade - bStep);
        for (int c = 0; c < nch; ++c)
        {
            const float o = (float) y[c] * (1.f - bypassFade) + dd[c] * bypassFade;
            d[c][i] = o;
            pout[c] = std::max (pout[c], std::abs (o));
        }
    }
    if (! bypass)
    {
        for (int c = 0; c < nch; ++c)
        {
            if (pin[c] > inPeak[c].load()) inPeak[c] = pin[c];
            if (pout[c] > outPeak[c].load()) outPeak[c] = pout[c];
            if (pin[c] > inHold.load()) inHold = pin[c];
            if (pout[c] > outHold.load()) outHold = pout[c];
        }
        driveLevelDb = 20.f * std::log10 (std::max (dpeak, 1e-6f));
    }
}

void PreTAudioProcessor::syncLinked()
{
    static const char* base[5] = { "inp", "gain", "hpf", "drive", "out" };
    juce::RangedAudioParameter* pr[2][5];
    for (int c = 0; c < 2; ++c) for (int b = 0; b < 5; ++b) pr[c][b] = apvts.getParameter (ch (base[b], c));
    const int mode = (int) apvts.getRawParameterValue ("mode")->load();
    const bool link = apvts.getRawParameterValue ("link")->load() > 0.5f;
    auto track = [&] { for (int c = 0; c < 2; ++c) for (int b = 0; b < 5; ++b) lastVal[c][b] = pr[c][b]->getValue(); };
    if (mode == 0 || ! link) { track(); wasStereo = (mode == 0); lastLink = link && mode != 0; return; }
    if (wasStereo || ! lastLink)
        for (int b = 0; b < 5; ++b) { if (pr[1][b]->getValue() != pr[0][b]->getValue()) pr[1][b]->setValueNotifyingHost (pr[0][b]->getValue()); }
    else
        for (int b = 0; b < 5; ++b)
        {
            const float v0 = pr[0][b]->getValue(), v1 = pr[1][b]->getValue();
            if (v0 != lastVal[0][b] && v0 != v1) pr[1][b]->setValueNotifyingHost (v0);
            else if (v1 != lastVal[1][b] && v0 != v1) pr[0][b]->setValueNotifyingHost (v1);
        }
    track(); wasStereo = false; lastLink = true;
}

//==============================================================================
// Presets, A/B, etat
const std::vector<PreTAudioProcessor::FactoryPreset>& PreTAudioProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Init",                 { { "model", 0 }, { "tr1", 1 }, { "tr2", 1 }, { "gain0", 7 }, { "drive0", 0 }, { "out0", 5 }, { "inp0", 1 }, { "hpf0", 0 } } },
        { "Master Neutral Lundahl", { { "model", 0 }, { "tr1", 1 }, { "tr2", 1 }, { "gain0", 5 }, { "drive0", 0 }, { "out0", 5 }, { "inp0", 1 }, { "hpf0", 0 }, { "os", 1 } } },
        { "Master Neutral OEP",   { { "model", 0 }, { "tr1", 0 }, { "tr2", 0 }, { "gain0", 5 }, { "drive0", 0 }, { "out0", 5 }, { "inp0", 1 }, { "hpf0", 0 }, { "os", 1 } } },
        { "Warm Bus",             { { "model", 0 }, { "tr1", 1 }, { "tr2", 1 }, { "gain0", 8 }, { "drive0", 6 }, { "out0", 5 }, { "inp0", 1 }, { "hpf0", 0 } } },
        { "Faithful G9 Line",     { { "model", 1 }, { "tr1", 0 }, { "tr2", 0 }, { "gain0", 7 }, { "drive0", 0 }, { "out0", 5 }, { "inp0", 1 }, { "hpf0", 0 } } },
        { "Faithful G9 Mic",      { { "model", 1 }, { "tr1", 0 }, { "tr2", 0 }, { "gain0", 7 }, { "drive0", 0 }, { "out0", 5 }, { "inp0", 0 }, { "hpf0", 1 } } },
        { "Heavy Drive",          { { "model", 0 }, { "tr1", 1 }, { "tr2", 1 }, { "gain0", 10 }, { "drive0", 12 }, { "out0", 5 }, { "inp0", 1 }, { "hpf0", 2 }, { "os", 2 } } },
    };
    return p;
}

void PreTAudioProcessor::loadFactoryPreset (int index)
{
    const auto& ps = factoryPresets();
    if (index < 0 || index >= (int) ps.size()) return;
    for (const auto& kv : ps[(size_t) index].values)
        if (auto* prm = apvts.getParameter (kv.first))
            prm->setValueNotifyingHost (prm->convertTo0to1 (kv.second));
    currentPresetName = ps[(size_t) index].name;
}

juce::StringArray PreTAudioProcessor::getUserPresetNames() const
{
    juce::StringArray r;
    for (auto& f : userDir().getChildFile ("presets").findChildFiles (juce::File::findFiles, false, "*.xml"))
        r.add (f.getFileNameWithoutExtension());
    r.sort (true);
    return r;
}

bool PreTAudioProcessor::loadUserPreset (const juce::String& name)
{
    auto f = userDir().getChildFile ("presets").getChildFile (name + ".xml");
    if (auto xml = juce::XmlDocument::parse (f))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            currentPresetName = name;
            return true;
        }
    return false;
}

void PreTAudioProcessor::saveUserPreset (const juce::String& name)
{
    auto dir = userDir().getChildFile ("presets");
    dir.createDirectory();
    if (auto xml = apvts.copyState().createXml())
        xml->writeTo (dir.getChildFile (name + ".xml"));
    currentPresetName = name;
}

void PreTAudioProcessor::deleteUserPreset (const juce::String& name)
{
    userDir().getChildFile ("presets").getChildFile (name + ".xml").deleteFile();
}

void PreTAudioProcessor::selectAB (int slot)
{
    if (slot == abSlot) return;
    abState[abSlot] = apvts.copyState();
    abSlot = slot;
    apvts.replaceState (abState[slot].createCopy());
}

void PreTAudioProcessor::copyAB()
{
    abState[abSlot] = apvts.copyState();
    abState[1 - abSlot] = abState[abSlot].createCopy();
}

void PreTAudioProcessor::loadGlobalSettings()
{
    if (auto xml = juce::XmlDocument::parse (userDir().getChildFile ("settings.xml")))
        accentIndex = juce::jlimit (0, 5, xml->getIntAttribute ("accent", 0));
}

void PreTAudioProcessor::saveGlobalSettings() const
{
    userDir().createDirectory();
    juce::XmlElement x ("PreTSettings");
    x.setAttribute ("accent", accentIndex);
    x.writeTo (userDir().getChildFile ("settings.xml"));
}

void PreTAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("uiW", uiWidth);
        xml->setAttribute ("uiH", uiHeight);
        xml->setAttribute ("preset", currentPresetName);
        xml->setAttribute ("ab", abSlot);
        auto other = abState[1 - abSlot];
        if (other.isValid())
            if (auto ox = other.createXml()) { ox->setTagName ("OtherSlot"); xml->addChildElement (ox.release()); }
        copyXmlToBinary (*xml, dest);
    }
}

void PreTAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            uiWidth = xml->getIntAttribute ("uiW", uiWidth);
            uiHeight = xml->getIntAttribute ("uiH", uiHeight);
            currentPresetName = xml->getStringAttribute ("preset", "Init");
            abSlot = xml->getIntAttribute ("ab", 0);
            if (auto* o = xml->getChildByName ("OtherSlot"))
            {
                o->setTagName (apvts.state.getType().toString());
                abState[1 - abSlot] = juce::ValueTree::fromXml (*o);
                xml->removeChildElement (o, true);
            }
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            abState[abSlot] = apvts.copyState();
        }
}

juce::AudioProcessorEditor* PreTAudioProcessor::createEditor() { return new PreTAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PreTAudioProcessor(); }
