// Films the TRAUNWERK editor while it plays, for teaser videos.
// Usage: TraunwerkCapture <outDir> [seconds] [preset]
// Writes frames/0000.jpg ... (editor at 2x, one per video frame at 30 fps)
// and audio.wav. The audio is rendered offline in step with the frames.

#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "../Source/Presets.h"

namespace
{
    struct Head : juce::AudioPlayHead
    {
        double ppq = 0.0, bpm = 120.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (true);
            return p;
        }
    };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "capture"));
    const double seconds = argc > 2 ? juce::String (argv[2]).getDoubleValue() : 20.0;
    const juce::String presetName = argc > 3 ? juce::String (argv[3]) : juce::String ("Traunfall");
    out.getChildFile ("frames").createDirectory();

    constexpr double sr = 48000.0;
    constexpr int fps = 30, perFrame = (int) (sr / fps), block = 400;

    TraunwerkProcessor proc;
    Head head;
    proc.setPlayHead (&head);
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.setRandomSeed (2026);

    int preset = 0;
    for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.getProgramName (i) == presetName) preset = i;
    proc.applyPreset (preset);
    head.bpm = Presets::all()[(size_t) preset].bpm;
    proc.setParam (tw::id::feed, 0.45f);
    proc.selectedVoice = 1;
    proc.prepareToPlay (sr, block);

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);

    const int frames = (int) (seconds * fps);
    juce::AudioBuffer<float> audio (2, frames * perFrame), buf (2, block);
    juce::MidiBuffer midi;
    juce::JPEGImageFormat jpg;
    jpg.setQuality (0.92f);

    // optional events: "lawine@6.6" style arguments after the preset
    std::vector<double> lawineAt;
    for (int a = 4; a < argc; ++a)
    {
        const juce::String s (argv[a]);
        if (s.startsWith ("lawine@")) lawineAt.push_back (s.fromFirstOccurrenceOf ("@", false, false).getDoubleValue());
    }

    for (int f = 0; f < frames; ++f)
    {
        const double t = (double) f / fps;
        for (auto& l : lawineAt) if (l >= 0.0 && t >= l) { proc.triggerLawine(); l = -1.0; }

        for (int s = 0; s < perFrame; s += block)
        {
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) audio.copyFrom (c, f * perFrame + s, buf, c, 0, block);
            head.ppq += block * head.bpm / 60.0 / sr;
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (36);   // one editor timer tick
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::FileOutputStream os (out.getChildFile ("frames").getChildFile (juce::String (f).paddedLeft ('0', 4) + ".jpg"));
        jpg.writeImageToStream (img, os);
        if (f % 60 == 0) std::printf ("frame %d / %d\n", f, frames);
    }

    const auto wavFile = out.getChildFile ("audio.wav");
    wavFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (wavFile), sr, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    ed.reset();
    proc.setPlayHead (nullptr);
    std::printf ("done: %d frames\n", frames);
    return 0;
}
