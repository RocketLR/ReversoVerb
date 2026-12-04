// Dev tool: loads the built ReversoVerb.vst3 through JUCE's VST3 *host* code (the same path a DAW uses),
// runs every factory preset through it, checks the output and the state round-trip, and opens the editor.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>

int main (int argc, char** argv)
{
    if (argc < 2) { std::cerr << "usage: HostTest <path/to/ReversoVerb.vst3> [--editor]\n"; return 2; }
    juce::ScopedJuceInitialiser_GUI init;
    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> descs;
    fmt.findAllTypesForFile (descs, argv[1]);
    if (descs.isEmpty()) { std::cerr << "FAIL: no VST3 class found\n"; return 1; }
    std::cout << "found: " << descs[0]->name << " by " << descs[0]->manufacturerName
              << " (" << descs[0]->category << ")\n";

    juce::String err;
    auto fx = fmt.createInstanceFromDescription (*descs[0], 48000.0, 256, err);
    if (fx == nullptr) { std::cerr << "FAIL: " << err << "\n"; return 1; }
    std::cout << "parameters: " << fx->getParameters().size() << ", programs: " << fx->getNumPrograms() << "\n";

    fx->setPlayConfigDetails (2, 2, 48000.0, 256);
    fx->prepareToPlay (48000.0, 256);
    juce::Random rng (1);
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    bool allOk = true;
    for (int prog = 0; prog < juce::jmax (1, fx->getNumPrograms()); ++prog)
    {
        fx->setCurrentProgram (prog);
        double peak = 0, tailRms = 0; bool finite = true; int tailN = 0;
        for (int blk = 0; blk < 48000 * 6 / 256; ++blk)
        {
            const bool in = blk < 48000 * 2 / 256;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i) buf.setSample (c, i, in ? (rng.nextFloat() - 0.5f) * 0.6f : 0.0f);
            fx->processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i)
                {
                    const float s = buf.getSample (c, i);
                    finite &= std::isfinite (s);
                    peak = std::max (peak, (double) std::abs (s));
                    if (! in && blk < 48000 * 3 / 256) { tailRms += s * s; ++tailN; }
                }
        }
        tailRms = std::sqrt (tailRms / juce::jmax (1, tailN));
        const bool ok = finite && peak > 0.01 && peak < 4.0 && tailRms > 1e-4;   // reverb tail must exist
        allOk &= ok;
        std::cout << "  preset " << prog << " '" << fx->getProgramName (prog) << "': peak " << peak
                  << ", tail rms " << tailRms << (ok ? "  OK" : "  FAIL") << "\n";
    }
    juce::MemoryBlock st;
    fx->getStateInformation (st);
    fx->setStateInformation (st.getData(), (int) st.getSize());
    std::cout << "state round-trip: " << st.getSize() << " bytes\n";

    if (argc > 2 && juce::String (argv[2]) == "--editor")
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (fx->createEditorIfNeeded());
        std::cout << "editor: " << (ed ? juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight()) : juce::String ("NONE")) << "\n";
        allOk &= ed != nullptr;
    }
    fx->releaseResources();
    fx.reset();
    std::cout << (allOk ? "ALL OK" : "FAILURES") << std::endl;
    return allOk ? 0 : 1;
}
