// Nomi dei parametri come li vede l'host. Regola comune a tutti i plugin:
// al massimo 14 caratteri, cosi' Ableton non li taglia.
//  1. Il nome e' "<sezione> <comando>" (o solo "<comando>"), con le parole dell'interfaccia.
//  2. Se in una sezione anche un solo nome resta piu' lungo di 14 caratteri dopo aver
//     abbreviato il comando, si abbrevia la parola della sezione in tutti i suoi nomi.
//  3. Poi, nome per nome, se e' ancora piu' lungo di 14 caratteri si abbrevia il comando.
// Le abbreviazioni sono sempre le stesse (tabella qui sotto, uguale in tutti i plugin).
// Dal 7/12/2026 i nomi sono in inglese, come tutta l'interfaccia.
// Cambia solo il nome mostrato: l'identificativo del parametro resta quello di sempre.
#pragma once

#include <juce_core/juce_core.h>

namespace paramnames
{

constexpr int maxLength = 14;

inline juce::String abbreviation (const juce::String& word)
{
    static const char* table[][2] = {
        { "length", "len." },         { "Length", "Len." },         { "pitch", "pitch" },
        { "frequency", "freq." },     { "Frequency", "Freq." },     { "resonance", "res." },
        { "Resonance", "Res." },      { "width", "wid." },          { "Width", "Wid." },
        { "level", "lvl" },           { "Level", "Lvl" },           { "drop", "drop" },
        { "min", "min" },             { "max", "max" },             { "Start", "Start" },
        { "quantize", "quant." },     { "Quantize", "Quant." },     { "Quantization", "Quant." },
        { "Distance", "Dist." },      { "distance", "dist." },      { "Digital", "Dig." },
        { "Burst", "Burst" },         { "Noise", "Noise" },         { "Sensitivity", "Sens." },
        { "sensitivity", "sens." },   { "Electronic", "Elec." },    { "Saturation", "Sat." },
        { "Randomness", "Rand." },    { "randomness", "rand." },    { "Reference", "Ref." },
        { "attack", "att." },         { "Attack", "Att." },         { "attacks", "att." },
        { "Transpose", "Transp." },   { "Velocity", "Vel." },       { "velocity", "vel." },
        { "Restart", "Restart" },     { "crossover", "xover" },     { "Crossover", "Xover" },
        { "sixteenths", "/16" },      { "fragment", "frag." },      { "Fragment", "Frag." },
        { "input", "in" },            { "Depth", "Depth" },         { "depth", "depth" },
        { "pulse", "pulse" },         { "Harmonics", "Harm." },     { "harmonics", "harm." },
        { "spectral", "spectr." },    { "Spectral", "Spectr." },    { "Chord", "Chord" },
        { "chord", "chord" },         { "snapshot", "snap." },      { "Snapshot", "Snap." },
        { "threshold", "thr." },      { "Threshold", "Thr." },      { "compensation", "comp." },
        { "Compensation", "Comp." },  { "sharpness", "sharp." },    { "Transition", "Trans." },
        { "transition", "trans." },   { "Brightness", "Bright." },  { "Inharmonicity", "Inharm." },
        { "Portamento", "Porta." },   { "Feedback", "Fdbk" },       { "Darkening", "Dark." },
        { "density", "dens." },       { "Density", "Dens." },       { "Position", "Pos." },
        { "Direction", "Dir." },      { "Quality", "Qual." },       { "Rotation", "Rot." },
        { "number", "num." },         { "amount", "amt" },          { "Amount", "Amt" },
        { "Spiral", "Spiral" },       { "weight", "wt" },           { "Weight", "Wt" },
        { "character", "char." },     { "Release", "Rel." },        { "release", "rel." },
        { "Sustain", "Sus." },        { "Decay", "Dec." },          { "decay", "dec." },
        { "repetitions", "reps" },    { "Repetitions", "Reps" },    { "Strong", "Strong" },
        { "sensit.", "sens." },
    };
    for (const auto& row : table)
        if (word == juce::String::fromUTF8 (row[0]))
            return juce::String::fromUTF8 (row[1]);
    return word;
}

// Nomi troppo lunghi senza una parola sola da abbreviare.
inline juce::String fixedName (const juce::String& full)
{
    if (full == "Sound choice") return "Sound choice";
    if (full == "Stay in scale") return "Stay in scale";
    if (full == "On note change") return "Note change";
    if (full == "Attack click") return "Attack click";
    if (full == "Drop in step") return "Step drop";
    if (full == "Amount over time") return "Amount/time";
    if (full == "Velocity sensitivity") return "Vel. sens.";
    if (full == "Attack sensitivity") return "Attack sens.";
    if (full == "Level compensation") return "Level comp.";
    if (full == "Volume compensation") return "Volume comp.";
    if (full == "Strongest harmonics") return "Top harmonics";
    if (full == "How many harmonics") return "Harmonics";
    if (full == "Snapshot blend") return "Snap blend";
    if (full == "Pattern snapshots") return "Snap pattern";
    if (full == "Crossover threshold") return "Xover thresh.";
    if (full == "Wear randomness") return "Wear random";
    if (full == "Follows the note") return "Follow note";
    if (full == "Wow and flutter") return "Wow/flutter";
    return full;
}

inline juce::String join (const juce::String& section, const juce::String& command)
{
    return section.isEmpty() ? command : section + " " + command;
}

// Abbrevia le parole del comando, una alla volta da destra, finche' il nome non sta.
inline juce::String fitCommand (const juce::String& section, const juce::String& command)
{
    auto words = juce::StringArray::fromTokens (command, " ", "");
    for (int i = words.size() - 1; i >= 0 && join (section, words.joinIntoString (" ")).length() > maxLength; --i)
        words.set (i, abbreviation (words[i]));
    return join (section, words.joinIntoString (" "));
}

// True se la parola della sezione va abbreviata per tutta la sezione.
inline bool sectionNeedsShort (const juce::String& section, const juce::StringArray& commands)
{
    for (const auto& c : commands)
        if (fitCommand (section, c).length() > maxLength)
            return true;
    return false;
}

inline juce::String name (const juce::String& section, const juce::String& command, bool shortSection)
{
    const auto sec = shortSection ? abbreviation (section) : section;
    return fitCommand (sec, fixedName (command));
}

// Nome di un comando senza sezione.
inline juce::String name (const juce::String& command)
{
    return fitCommand ({}, fixedName (command));
}

} // namespace paramnames
