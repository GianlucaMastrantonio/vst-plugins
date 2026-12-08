// Impulsi / Risposta: Avvio (dalla 0.2), indipendente da JUCE.
//
// Avvio spento: le note (o gli attacchi) nuovi non suonano, i suoni gia' partiti
// finiscono da soli. Avvio acceso: si riparte dal punto scelto con "quantizza avvio"
// (subito, dal sedicesimo successivo, dalla battuta successiva). A trasporto fermo
// l'avvio vale subito. Il riferimento (brano o avvio) lo applica il plugin: con
// "brano" la sequenza avanza anche ad Avvio spento, senza suonare, e all'accensione
// e' dove sarebbe stata; con "avvio" all'accensione sequenza e casualita' ripartono
// da capo.
#pragma once

#include <cmath>

namespace impulsi
{

enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

class StartGate
{
public:
    // A ogni blocco. Restituisce true se l'avvio e' scattato adesso (trasporto fermo).
    bool update (bool run, StartQuant q, bool playing, double ppq, double barQ, double barStartPpq)
    {
        quant = q; bar = barQ > 0.0 && std::isfinite (barQ) ? barQ : 4.0; barStart = barStartPpq;
        if (! run)
        {
            running = false;
            pending = false;
            return false;
        }
        if (! running && ! pending)
        {
            pending = true;
            startAtQ = quantized (ppq);
        }
        else if (pending && playing && ppq < lastPpq - 1e-6)
            startAtQ = quantized (ppq);   // salto indietro (loop): il punto si ricalcola
        lastPpq = ppq;
        if (pending && ! playing)
        {
            pending = false;
            running = true;
            return true;
        }
        return false;
    }

    // Per ogni evento, alla sua posizione in quarti. true se l'evento suona; started
    // diventa true se l'avvio e' scattato proprio con questo evento.
    bool open (double ppqAt, bool playing, bool& started)
    {
        started = false;
        if (pending && playing && ppqAt + 1e-9 >= startAtQ)
        {
            pending = false;
            running = true;
            started = true;
        }
        return running;
    }

    bool isRunning() const { return running; }
    bool isPending() const { return pending; }
    double startAt() const { return startAtQ; }

private:
    double quantized (double q) const
    {
        if (quant == StartQuant::sixteenth)
            return std::ceil (q / 0.25 - 1e-9) * 0.25;
        if (quant == StartQuant::bar)
            return barStart + std::fmax (0.0, std::ceil ((q - barStart) / bar - 1e-9)) * bar;
        return q;
    }

    bool running = true, pending = false;
    double startAtQ = 0.0, bar = 4.0, barStart = 0.0, lastPpq = 0.0;
    StartQuant quant = StartQuant::sixteenth;
};

} // namespace impulsi
