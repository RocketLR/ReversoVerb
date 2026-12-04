// Dev tool: renders the editor headlessly to PNG (no host needed). Not part of the plugin.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    ReversoVerbProcessor proc;

    if (out.getFileName() == "--audio")   // smoke test: every preset, float + double, state round-trip
    {
        juce::Random rng (1);
        for (int prog = 0; prog < proc.getNumPrograms(); ++prog)
        {
            proc.setCurrentProgram (prog);
            proc.setPlayConfigDetails (2, 2, 48000.0, 256);
            proc.prepareToPlay (48000.0, 256);
            juce::AudioBuffer<float> bf (2, 256); juce::AudioBuffer<double> bd (2, 256); juce::MidiBuffer m;
            double peak = 0; bool finite = true;
            for (int blk = 0; blk < 48000 * 8 / 256; ++blk)
            {
                const bool in = blk < 48000 * 2 / 256;
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i)
                    {
                        const float x = in ? (rng.nextFloat() - 0.5f) * 0.6f : 0.0f;
                        bf.setSample (c, i, x); bd.setSample (c, i, x);
                    }
                proc.processBlock (bf, m); proc.processBlock (bd, m);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i)
                    {
                        finite &= std::isfinite (bf.getSample (c, i)) && std::isfinite (bd.getSample (c, i));
                        peak = std::max (peak, (double) std::abs (bf.getSample (c, i)));
                    }
            }
            std::cout << "preset " << prog << " '" << proc.getProgramName (prog) << "': peak " << peak
                      << (finite ? " ok" : " NON-FINITE!") << std::endl;
        }
        juce::MemoryBlock st; proc.getStateInformation (st); proc.setStateInformation (st.getData(), (int) st.getSize());
        std::cout << "state round-trip " << st.getSize() << " bytes ok" << std::endl;
        return 0;
    }
    if (argc > 2) proc.setCurrentProgram (juce::String (argv[2]).getIntValue());
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (1000, 680);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << "wrote " << out.getFullPathName() << std::endl;
    return 0;
}
