// Test numerici del motore di Bande. Stampa le misure; esce con 1 se un controllo fallisce.

#include "../src/Engine.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace bande;

namespace
{
    int failures = 0;
    void check (bool ok, const std::string& what)
    {
        std::printf ("  [%s] %s\n", ok ? "ok" : "NO", what.c_str());
        if (! ok) ++failures;
    }
    std::string f (double v, int d = 2) { char b[64]; std::snprintf (b, sizeof b, "%.*f", d, v); return b; }
    double db (double g) { return 20.0 * std::log10 (std::max (g, 1e-300)); }

    struct Host
    {
        double sr = 48000.0;
        int block = 256;
        bool playing = true;
        double ppq = 0.0;
        // tempo del blocco b (per le rampe)
        std::function<double (int)> bpmAt = [] (int) { return 120.0; };
    };

    struct Out
    {
        std::vector<float> l, r;
        std::vector<std::pair<int, long>> hits;      // banda, campione assoluto
        std::vector<long> blockStart;
        std::vector<double> blockPpq, blockDq;
    };

    // Elabora tutto l'ingresso a blocchi. Il parametro p puo' cambiare a ogni blocco con pf.
    Out run (Engine& e, const std::vector<float>& inL, const std::vector<float>& inR, Params p, Host h,
             std::function<void (int, Params&, Transport&)> pf = nullptr)
    {
        Out o;
        o.l = inL; o.r = inR;
        const long n = (long) inL.size();
        double ppq = h.ppq;
        int b = 0;
        for (long s = 0; s < n; s += h.block, ++b)
        {
            const int len = (int) std::min<long> (h.block, n - s);
            Transport t;
            t.playing = h.playing; t.hasPpq = true; t.ppq = ppq; t.bpm = h.bpmAt (b); t.barQ = 4.0;
            if (pf) pf (b, p, t);
            o.blockStart.push_back (s); o.blockPpq.push_back (t.ppq); o.blockDq.push_back (t.bpm / (60.0 * h.sr));
            float* io[2] = { o.l.data() + s, o.r.data() + s };
            e.process (io, 2, len, p, t);
            for (const auto& hit : e.lastHits()) o.hits.push_back ({ hit.band, s + hit.sample });
            ppq = t.ppq + len * t.bpm / (60.0 * h.sr);
        }
        return o;
    }

    std::vector<float> noise (long n, double amp, unsigned seed)
    {
        std::mt19937 g (seed);
        std::uniform_real_distribution<double> u (-amp, amp);
        std::vector<float> v ((size_t) n);
        for (auto& x : v) x = (float) u (g);
        return v;
    }

    std::vector<float> sine (long n, double hz, double amp, double sr)
    {
        std::vector<float> v ((size_t) n);
        for (long i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2.0 * M_PI * hz * i / sr));
        return v;
    }

    Rows openRows()
    {
        Rows r;
        for (auto& b : r) { b.times.size = 0; b.attackMs = 2.0; b.releaseMs = 100.0; b.volDb = 0.0; }
        return r;
    }

    Rows closedRows()
    {
        Rows r = openRows();
        for (auto& b : r) parseTimes ("4s", b.times);
        return r;
    }

    double rms (const std::vector<float>& v, long a, long b)
    {
        double s = 0.0;
        for (long i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i];
        return std::sqrt (s / std::max (1L, b - a));
    }

    // errore fra uscita e ingresso ritardato di N
    void reconError (const std::vector<float>& x, const std::vector<float>& y, int N, long from, double& maxErr, double& rmsDb)
    {
        double m = 0.0, se = 0.0, sx = 0.0;
        for (long i = from; i < (long) y.size(); ++i)
        {
            const double d = (double) y[(size_t) i] - (double) x[(size_t) (i - N)];
            m = std::max (m, std::abs (d));
            se += d * d;
            sx += (double) x[(size_t) (i - N)] * x[(size_t) (i - N)];
        }
        maxErr = m;
        rmsDb = 10.0 * std::log10 (std::max (se, 1e-300) / std::max (sx, 1e-300));
    }
}

int main()
{
    std::printf ("Bande 0.1, test del motore\n\n");

    // ------------------------------------------------------------ 1. righe
    std::printf ("1. Righe di testo\n");
    {
        TimeLine t;
        check (parseTimes ("4 2t 2t 2t 1/2 3s", t) && t.size == 6, "riga valida con terzine, frazioni e pause");
        check (std::abs (timesSum16 (t) - (4 + 4 + 0.5 + 3)) < 1e-12, "somma 11½ sedicesimi");
        check (formatSixteenths (9.5) == "9½" && formatSixteenths (6.5) == "6½" && formatSixteenths (16.0 / 3.0) == "5⅓",
               "formato 9½ 6½ 5⅓ (" + formatSixteenths (9.5) + " " + formatSixteenths (6.5) + " " + formatSixteenths (16.0 / 3.0) + ")");
        TimeLine keep = t;
        check (! parseTimes ("4 x 2", keep) && keep.size == 6, "riga con errore rifiutata, resta la precedente");
        check (parseTimes ("", keep) && keep.size == 0, "riga vuota valida (band always open)");
        const auto d = describeTimes ("4 2r >3 3q 2ss");
        bool msgs = d.size() == 5 && d[0].ok && ! d[1].ok && ! d[2].ok && ! d[3].ok && ! d[4].ok;
        for (const auto& i : d) std::printf ("     %s -> %s\n", i.text.c_str(), i.what.c_str());
        check (msgs, "errori spiegati per ogni gettone");
        double ms = 0; std::string why;
        bool ok = parseAttack ("0", ms, why) && std::abs (ms - 0.5) < 1e-12 && ! why.empty();
        check (ok, "attacco 0 limitato a 0,5 ms (" + why + ")");
        check (parseRelease ("150,5", ms, why) && std::abs (ms - 150.5) < 1e-12, "rilascio con virgola decimale");
        ok = ! parseRelease ("abc", ms, why);
        check (ok, "release non numerico rifiutato (" + why + ")");
        double v = 0; bool mute = false;
        check (parseVolume ("-6 dB", v, mute, why) && v == -6.0 && ! mute, "volume -6 dB");
        check (parseVolume ("mute", v, mute, why) && mute, "volume muta");
        std::vector<double> c;
        ok = ! parseCenters ("100 200 300", 8, 48000.0, c, why);
        check (ok, "frequenze a mano: numero sbagliato (" + why + ")");
        ok = ! parseCenters ("100 200 190 800 1.6k 3.2k 6.4k 12.8k", 8, 48000.0, c, why);
        check (ok, "frequenze a mano: non crescenti (" + why + ")");
        ok = ! parseCenters ("100 200 400 800 1.6k 3.2k 6.4k 30k", 8, 48000.0, c, why);
        check (ok, "frequenze a mano: oltre 0,45 sr (" + why + ")");
        check (parseCenters ("100 200 400 800 1.6k 3.2k 6.4k 12.8k", 8, 48000.0, c, why) && c.size() == 8 && c[4] == 1600.0, "frequenze a mano valide, con k");
    }

    // ------------------------------------------------------------ 2. maschere
    std::printf ("\n2. Maschere delle bands (partizione dell'unità)\n");
    {
        double worst = 0.0, minPeak = 1.0;
        std::vector<double> man { 100, 200, 400, 800, 1600, 3200, 6400, 12800 };
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int B : { 8, 16 })
                for (int m = 0; m < 2; ++m)
                {
                    if (m == 1 && B != 8) continue;
                    const auto l = computeLayout (B, 60.0, 16000.0, m ? &man : nullptr, sr, fftSizeFor (sr));
                    for (int i = 0; i <= 4000; ++i)
                    {
                        const double fq = i * sr / 2.0 / 4000.0;
                        double s = 0.0;
                        for (int k = 0; k < B; ++k)
                        {
                            const double w = bandWeight (l, k, fq);
                            if (w < -1e-15 || w > 1.0 + 1e-15) worst = 1.0;
                            s += w;
                        }
                        worst = std::max (worst, std::abs (s - 1.0));
                    }
                    for (int k = 1; k < B - 1; ++k) minPeak = std::min (minPeak, bandWeight (l, k, l.center[(size_t) k]));
                }
        check (worst < 1e-12, "somma dei pesi = 1 su ogni frequenza (scarto massimo " + std::to_string (worst) + ")");
        check (minPeak > 0.999, "peso al centro di ogni banda interna: minimo " + f (minPeak, 4));
        const auto l = computeLayout (8, 60.0, 16000.0, nullptr, 48000.0, 4096);
        std::printf ("     8 bande, 60 Hz .. 16 kHz: bordi");
        for (int j = 0; j <= 8; ++j) std::printf (" %.0f", l.edge[(size_t) j]);
        std::printf (" Hz\n");
    }

    // ------------------------------------------------------------ 3. ricostruzione
    std::printf ("\n3. Ricostruzione con tutte le bande aperte a 0 dB\n");
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int B : { 8, 16 })
        {
            Engine e; e.prepare (sr, 2); e.setRows (openRows());
            const long n = (long) (sr * 3.0);
            auto xl = noise (n, 0.5, 1), xr = noise (n, 0.5, 2);
            Params p; p.bands = B;
            Host h; h.sr = sr; h.block = 511;
            const auto o = run (e, xl, xr, p, h);
            const int N = e.latencySamples();
            double mL, rL, mR, rR;
            reconError (xl, o.l, N, N, mL, rL);
            reconError (xr, o.r, N, N, mR, rR);
            check (std::max (mL, mR) < 1e-6 && e.reconErrorForTest() < 1e-12,
                   "sr " + f (sr, 0) + ", " + std::to_string (B) + " bande, N = " + std::to_string (N) + ": uscita float uguale all'ingresso ritardato"
                   + (std::max (mL, mR) == 0.0 ? std::string (" (identica)") : " (scarto " + f (db (std::max (mL, mR)), 1) + " dBFS)")
                   + "; somma delle bands in double: scarto " + f (db (e.reconErrorForTest()), 1) + " dBFS");
        }
    {
        // righe col pattern ma profondita' 0: il guadagno resta 1
        Engine e; e.prepare (48000.0, 2);
        Rows r = openRows();
        for (int k = 0; k < maxBands; ++k) parseTimes (k % 2 ? "3 1s" : "2 2", r[(size_t) k].times);
        e.setRows (r);
        Params p; p.bands = 16; p.depth = 0.0;
        const long n = 48000 * 3;
        auto x = noise (n, 0.5, 3);
        const auto o = run (e, x, x, p, Host {});
        double m, rr; reconError (x, o.l, 4096, 4096, m, rr);
        check (m < 1e-6, "pattern attivo con profondità 0: errore massimo " + f (db (m), 1) + " dBFS");
    }
    {
        // cambi di bande, fmin, fmax e frequenze a mano durante il suono: la somma resta l'originale
        Engine e; e.prepare (48000.0, 2); e.setRows (openRows());
        e.setCenters ({ 100, 200, 400, 800, 1600, 3200, 6400, 12800 });
        const long n = 48000 * 6;
        auto x = noise (n, 0.5, 4);
        Params p;
        std::mt19937 g (9);
        const auto o = run (e, x, x, p, Host {}, [&] (int b, Params& pp, Transport&)
        {
            if (b % 37 == 0) pp.bands = (g() & 1) ? 16 : 8;
            if (b % 11 == 0) { pp.fmin = 20.0 + (g() % 1000); pp.fmax = 2000.0 + (g() % 18000); }
            if (b % 53 == 0) pp.manual = (g() & 1);
        });
        double m, rr; reconError (x, o.l, 4096, 4096, m, rr);
        check (m < 1e-6, "cambi di 8/16 bande, fmin, fmax, a mano durante il suono: errore massimo " + f (db (m), 1) + " dBFS");
    }

    // ------------------------------------------------------------ 4. latenza
    std::printf ("\n4. Latenza\n");
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Engine e; e.prepare (sr, 2); e.setRows (openRows());
        const long n = (long) sr;
        std::vector<float> x ((size_t) n, 0.0f);
        x[5000] = 0.5f;
        const auto o = run (e, x, x, Params {}, Host { sr, 333 });
        long at = 0;
        for (long i = 0; i < n; ++i) if (std::abs (o.l[(size_t) i]) > std::abs (o.l[(size_t) at])) at = i;
        check (at - 5000 == e.latencySamples() && std::abs (o.l[(size_t) at] - 0.5f) < 1e-6,
               "sr " + f (sr, 0) + ": impulso ritardato di " + std::to_string (at - 5000) + " campioni, latenza dichiarata "
               + std::to_string (e.latencySamples()) + " (" + f (1000.0 * e.latencySamples() / sr, 1) + " ms)");
    }

    // ------------------------------------------------------------ 5. isolamento
    std::printf ("\n5. Isolamento delle bande (sinusoide al centro di una banda, uscita di un'altra)\n");
    for (int B : { 8, 16 })
    {
        const double sr = 48000.0;
        const auto l = computeLayout (B, 60.0, 16000.0, nullptr, sr, 4096);
        double ownMin = 1e9, ownMinHi = 1e9, adjMaxHi = -1e9, farMax = -1e9;
        std::printf ("     %d bande, 60 Hz .. 16 kHz, 48 kHz (N = 4096): centro, livello proprio, peggiore banda vicina\n", B);
        for (int j = 0; j < B; ++j)
        {
            const auto x = sine (48000, l.center[(size_t) j], 0.5, sr);
            double own = 0.0, adj = -1e9;
            for (int k = std::max (0, j - 3); k <= std::min (B - 1, j + 3); ++k)
            {
                Engine e; e.prepare (sr, 2); e.setRows (openRows()); e.soloForTest (k);
                Params p; p.bands = B;
                const auto o = run (e, x, x, p, Host {});
                const double lv = db (rms (o.l, 12000, 48000) / (0.5 / std::sqrt (2.0)));
                if (k == j) own = lv;
                else if (std::abs (k - j) == 1) adj = std::max (adj, lv);
                else farMax = std::max (farMax, lv);
            }
            std::printf ("       %2d  %8.1f Hz  %6.2f dB  %7.1f dB\n", j + 1, l.center[(size_t) j], own, adj);
            ownMin = std::min (ownMin, own);
            if (l.center[(size_t) j] > 500.0) { ownMinHi = std::min (ownMinHi, own); adjMaxHi = std::max (adjMaxHi, adj); }
        }
        check (ownMin > -1.0 && ownMinHi > -0.01, std::to_string (B) + " bande: livello nella propria banda almeno " + f (ownMin) + " dB (sopra i 500 Hz " + f (ownMinHi, 3) + " dB)");
        check (adjMaxHi < -30.0 && farMax < -40.0, std::to_string (B) + " bande: banda vicina sopra i 500 Hz al massimo " + f (adjMaxHi, 1)
               + " dB, a 2 o 3 bande al massimo " + f (farMax, 1) + " dB");
    }

    // ------------------------------------------------------------ 6. aperture ai tempi esatti
    std::printf ("\n6. Aperture ai tempi esatti\n");
    {
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2);
        Rows r = closedRows();
        parseTimes ("4", r[0].times); parseTimes ("3", r[1].times); parseTimes ("2t", r[2].times); parseTimes ("1 1s 3", r[3].times);
        e.setRows (r);
        Params p; p.bands = 8;
        const long n = (long) (sr * 8);
        std::vector<float> x ((size_t) n, 0.0f);
        const auto o = run (e, x, x, p, Host { sr, 256 });
        const int N = e.latencySamples();
        const double dq = 120.0 / (60.0 * sr);
        // atteso: primo campione s con (s - N) dq >= tempo del colpo
        auto expected = [&] (int band)
        {
            std::vector<long> v;
            TimeLine tl = r[(size_t) band].times;
            double tq = 0.0; int i = 0;
            while (true)
            {
                const long s = (long) std::ceil (tq / dq - 1e-9 / dq) + N;
                if (s >= n) break;
                if (! tl.steps[(size_t) i].rest && s >= N) v.push_back (s);
                tq += tl.steps[(size_t) i].len16 / 4.0;
                i = (i + 1) % tl.size;
            }
            return v;
        };
        bool all = true; int count = 0; long worst = 0;
        for (int band = 0; band < 4; ++band)
        {
            std::vector<long> got;
            for (const auto& h : o.hits) if (h.first == band) got.push_back (h.second);
            const auto ex = expected (band);
            if (got.size() != ex.size()) all = false;
            for (size_t i = 0; i < std::min (got.size(), ex.size()); ++i) { worst = std::max (worst, std::abs (got[i] - ex[i])); ++count; }
        }
        check (all && worst == 0, "tempo fisso 120: " + std::to_string (count) + " aperture, scarto massimo " + std::to_string (worst) + " campioni");
        bool restsQuiet = true;
        for (const auto& h : o.hits) if (h.first >= 4) restsQuiet = false;
        check (restsQuiet, "le righe di sole pause non aprono mai");
    }
    {
        // rampa di tempo da 90 a 150 in 12 s; atteso dal tempo del contenuto (posizione dell'ingresso N campioni prima)
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2);
        Rows r = closedRows();
        parseTimes ("4", r[0].times); parseTimes ("1", r[1].times); parseTimes ("2t 2t 2t 1/2 3s", r[2].times);
        e.setRows (r);
        const long n = (long) (sr * 12);
        const int blocks = (int) (n / 200 + 1);
        Host h { sr, 200 };
        h.bpmAt = [&] (int b) { return 90.0 + 60.0 * b / blocks; };
        std::vector<float> x ((size_t) n, 0.0f);
        const auto o = run (e, x, x, Params {}, h);
        const int N = e.latencySamples();
        // tempo del contenuto all'uscita s: posizione dell'ingresso al campione s - N
        auto qAt = [&] (long m)
        {
            if (m < 0) return o.blockPpq[0] + m * o.blockDq[0];
            const size_t b = (size_t) (m / 200);
            return o.blockPpq[b] + (m - o.blockStart[b]) * o.blockDq[b];
        };
        long worst = 0; int count = 0; bool sizes = true;
        for (int band = 0; band < 3; ++band)
        {
            std::vector<long> got, ex;
            for (const auto& hh : o.hits) if (hh.first == band) got.push_back (hh.second);
            const TimeLine& tl = r[(size_t) band].times;
            double tq = 0.0; int i = 0; long s = N;
            while (s < n)
            {
                while (s < n && qAt (s - N) + 1e-9 < tq) ++s;
                if (s >= n) break;
                if (! tl.steps[(size_t) i].rest) ex.push_back (s);
                tq += tl.steps[(size_t) i].len16 / 4.0;
                i = (i + 1) % tl.size;
            }
            sizes = sizes && got.size() == ex.size();
            for (size_t k = 0; k < std::min (got.size(), ex.size()); ++k) { worst = std::max (worst, std::abs (got[k] - ex[k])); ++count; }
        }
        check (sizes && worst == 0, "rampa da 90 a 150 bpm: " + std::to_string (count) + " aperture, scarto massimo " + std::to_string (worst) + " campioni");
    }

    // ------------------------------------------------------------ 7. attacco e rilascio
    std::printf ("\n7. Attacco e rilascio\n");
    {
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2);
        Rows r = openRows();
        for (auto& b : r) { parseTimes ("8", b.times); b.attackMs = 10.0; b.releaseMs = 200.0; }
        e.setRows (r);
        const long n = (long) (sr * 4);
        std::vector<float> x ((size_t) n, 0.25f);   // costante: tutte le bande insieme danno l'inviluppo
        // la costante sta tutta nella banda 0 (0 Hz): per avere l'inviluppo puro serve la stessa riga in tutte
        const auto o = run (e, x, x, Params {}, Host { sr, 128 });
        const int N = e.latencySamples();
        long hit = -1;
        for (const auto& h : o.hits) if (h.first == 0 && h.second > N + 1000) { hit = h.second; break; }
        const double A = 0.010 * sr, R = 0.200 * sr;
        auto envAt = [&] (long s) { return o.l[(size_t) s] / 0.25; };
        const double eHalf = envAt (hit + (long) (A / 2));
        const double eTop = envAt (hit + (long) A);
        const double eRel = envAt (hit + (long) (A + R));
        const double eBefore = envAt (hit - 1);
        double maxStep = 0.0;
        for (long s = hit - 10; s < hit + (long) (A + R); ++s) maxStep = std::max (maxStep, (double) std::abs (envAt (s + 1) - envAt (s)));
        check (hit == N + 48000, "colpo al campione " + std::to_string (hit) + " (atteso " + std::to_string (N + 48000) + ")");
        check (std::abs (eBefore) < 1e-4, "prima del colpo la band è chiusa (" + f (eBefore, 6) + ")");
        check (std::abs (eHalf - 0.5) < 0.01, "a metà attack (5 ms) opening " + f (eHalf, 4));
        check (std::abs (eTop - 1.0) < 1e-3, "a fine attacco (10 ms) apertura " + f (eTop, 4));
        check (std::abs (db (eRel) + 60.0) < 0.5, "a fine rilascio (200 ms dopo) " + f (db (eRel), 2) + " dB");
        check (maxStep < 3.2 / A, "nessun salto: passo massimo dell'inviluppo " + f (maxStep, 5) + " (coseno: " + f (M_PI / 2 / A, 5) + ")");
    }
    {
        // attacco minimo e ripresa durante il rilascio: nessun salto
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2);
        Rows r = openRows();
        for (auto& b : r) { parseTimes ("1", b.times); b.attackMs = 0.0; b.releaseMs = 2000.0; }
        e.setRows (r);
        std::vector<float> x ((size_t) (sr * 3), 0.25f);
        const auto o = run (e, x, x, Params {}, Host { sr, 64 });
        double maxStep = 0.0, minEnv = 1.0;
        for (long s = 8192; s + 1 < (long) x.size(); ++s)
        {
            maxStep = std::max (maxStep, (double) std::abs (o.l[(size_t) s + 1] - o.l[(size_t) s]) / 0.25);
            minEnv = std::min (minEnv, (double) o.l[(size_t) s] / 0.25);
        }
        const double A = 0.0005 * sr;
        check (maxStep <= M_PI / 2 / A * 1.01, "attack 0 diventa 0,5 ms; ripresa dal valore corrente: passo massimo " + f (maxStep, 4)
               + ", apertura minima " + f (minEnv, 3));
    }
    {
        // volume di banda e muta, profondita' 50 %
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2);
        Rows r = closedRows();
        for (auto& b : r) b.volDb = -6.0;
        e.setRows (r);
        Params p; p.depth = 0.5;
        std::vector<float> x ((size_t) (sr * 2), 0.25f);
        const auto o = run (e, x, x, p, Host { sr, 256 });
        const double g = o.l[(size_t) 60000] / 0.25;
        check (std::abs (db (g) - (-6.0 + db (0.5))) < 0.05, "chiusa con profondità 50 % e volume -6 dB: " + f (db (g), 2) + " dB (atteso " + f (-6.0 + db (0.5), 2) + ")");
        r[0].mute = true; e.setRows (r);
        const auto o2 = run (e, x, x, p, Host { sr, 256 });
        check (std::abs (o2.l[(size_t) 60000]) < 1e-6, "band mute: silenzio");
    }

    // ------------------------------------------------------------ 8. frequenze a mano
    std::printf ("\n8. Frequenze a mano\n");
    {
        const double sr = 48000.0;
        std::vector<double> c;
        std::string why;
        parseCenters ("100 200 400 800 1.6k 3.2k 6.4k 12.8k", 8, sr, c, why);
        Engine e0; e0.prepare (sr, 2); e0.setCenters (c);
        Params p; p.manual = true;
        { std::vector<float> z (512, 0.0f); float* io[2] = { z.data(), z.data() }; e0.process (io, 1, 512, p, Transport {}); }
        const auto& L = e0.currentLayout();
        bool centersOk = L.manual;
        for (int k = 0; k < 8; ++k) centersOk = centersOk && std::abs (L.center[(size_t) k] / c[(size_t) k] - 1.0) < 1e-9;
        check (centersOk, "i centri delle bande sono quelli scritti (bordo 1-2: " + f (L.edge[1], 1) + " Hz = media geometrica di 100 e 200)");
        double own = 0.0, other = -1e9;
        for (int k : { 3, 2, 4 })
        {
            Engine e; e.prepare (sr, 2); e.setCenters (c); e.soloForTest (k);
            const auto x = sine (48000, 800.0, 0.5, sr);
            const auto o = run (e, x, x, p, Host {});
            const double lv = db (rms (o.l, 12000, 48000) / (0.5 / std::sqrt (2.0)));
            if (k == 3) own = lv; else other = std::max (other, lv);
        }
        check (std::abs (own) < 0.1 && other < -30.0, "sinusoide a 800 Hz: banda 4 a " + f (own, 2) + " dB, bande 3 e 5 al massimo " + f (other, 1) + " dB");
        Engine e1; e1.prepare (sr, 2); e1.setCenters ({});
        { std::vector<float> z (512, 0.0f); float* io[2] = { z.data(), z.data() }; e1.process (io, 1, 512, p, Transport {}); }
        check (! e1.currentLayout().manual, "frequenze a mano non valide: the uniform distribution is used");
    }

    // ------------------------------------------------------------ 9. Avvio
    std::printf ("\n9. Avvio\n");
    {
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2);
        Rows r = closedRows();
        e.setRows (r);
        auto x = noise ((long) (sr * 3), 0.5, 7);
        Params p; p.run = false;
        const auto o = run (e, x, x, p, Host { sr, 256 });
        double m, rr; reconError (x, o.l, 4096, 4096 + 480, m, rr);
        check (m < 1e-6, "Avvio spento: suono pulito (ritardato di N), errore massimo " + f (db (m), 1) + " dBFS");
        // acceso a meta' del brano con quantizzazione 1/16 e riferimento avvio
        Engine e2; e2.prepare (sr, 2);
        Rows r2 = closedRows(); parseTimes ("4", r2[0].times); e2.setRows (r2);
        Params p2; p2.run = false; p2.refStart = true; p2.startQuant = StartQuant::sixteenth;
        const long onAt = 53000;
        std::vector<float> z ((size_t) (sr * 4), 0.0f);
        const auto o2 = run (e2, z, z, p2, Host { sr, 100 }, [&] (int b, Params& pp, Transport&) { pp.run = b * 100 >= onAt; });
        const int N = e2.latencySamples();
        const double dq = 120.0 / (60.0 * sr);
        const double qPress = (onAt - N) * dq;                      // tempo del contenuto alla pressione
        const double startQ = std::ceil (qPress / 0.25 - 1e-9) * 0.25;
        const long exp0 = (long) std::ceil (startQ / dq - 1e-9) + N;
        long first = -1, second = -1;
        for (const auto& h : o2.hits) if (h.first == 0) { if (first < 0) first = h.second; else if (second < 0) second = h.second; }
        check (first == exp0 && second == exp0 + 24000, "Avvio a 1/16, riferimento avvio: primo colpo al campione " + std::to_string (first)
               + " (atteso " + std::to_string (exp0) + "), il secondo una semiminima dopo");
        // riferimento brano: la riga resta sulla griglia del brano
        Engine e3; e3.prepare (sr, 2); e3.setRows (r2);
        Params p3; p3.run = false; p3.refStart = false;
        const auto o3 = run (e3, z, z, p3, Host { sr, 100 }, [&] (int b, Params& pp, Transport&) { pp.run = b * 100 >= onAt; });
        bool grid = ! o3.hits.empty();
        for (const auto& h : o3.hits) if (h.first == 0) grid = grid && ((h.second - N) % 24000 == 0);
        check (grid, "riferimento brano: i colpi restano sulle semiminime del brano");
    }

    // ------------------------------------------------------------ 10. limitatore
    std::printf ("\n10. Limitatore di sicurezza\n");
    {
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2); e.setRows (openRows());
        auto x = sine ((long) sr * 2, 997.0, 0.88, sr);   // sotto -1 dBFS
        const auto o = run (e, x, x, Params {}, Host {});
        double m, rr; reconError (x, o.l, 4096, 4096, m, rr);
        check (e.limiterMinGain() == 1.0 && m < 1e-6, "sotto -1 dBFS trasparente: guadagno minimo " + f (e.limiterMinGain(), 3) + ", errore " + f (db (m), 1) + " dBFS");
        Engine e2; e2.prepare (sr, 2); e2.setRows (openRows());
        auto y = sine ((long) sr * 2, 997.0, 0.99, sr);
        Params p; p.outGain = std::pow (10.0, 12.0 / 20.0);
        const auto o2 = run (e2, y, y, p, Host {});
        double peak = 0.0;
        for (float v : o2.l) peak = std::max (peak, (double) std::abs (v));
        check (peak <= 1.0, "con +12 dB di volume il picco resta " + f (db (peak), 2) + " dBFS");
    }

    // ------------------------------------------------------------ 11. valori non finiti
    std::printf ("\n11. Valori non finiti\n");
    {
        Engine e; e.prepare (48000.0, 2);
        Rows r = openRows(); parseTimes ("1 2", r[3].times); e.setRows (r);
        auto x = noise (96000, 0.5, 8);
        x[1000] = NAN; x[2000] = INFINITY; x[3000] = -INFINITY; x[4000] = 1e30f;
        Params p; p.bands = 16;
        const auto o = run (e, x, x, p, Host {});
        bool finite = true; double peak = 0.0;
        for (float v : o.l) { finite = finite && std::isfinite (v); peak = std::max (peak, (double) std::abs (v)); }
        check (finite && peak <= 1.0, "NaN, infiniti e 1e30 in ingresso: uscita finita, picco " + f (peak, 3));
    }

    // ------------------------------------------------------------ 12. stress
    std::printf ("\n12. Stress\n");
    {
        const double sr = 48000.0;
        Engine e; e.prepare (sr, 2);
        Rows r;
        const char* pats[] = { "8", "4 4", "3 3 2", "1", "1/8", "64", "2t 2t 2t", "1s", "", "1/2 1/2 1s", "5", "7s 1" };
        std::mt19937 g (11);
        for (auto& b : r) { parseTimes (pats[g() % 12], b.times); b.attackMs = 0.5 + g() % 300; b.releaseMs = 1 + g() % 3000; b.volDb = -60.0 + g() % 72; }
        e.setRows (r);
        e.setCenters ({ 50, 90, 160, 300, 600, 1200, 2500, 5000 });
        const long n = (long) (sr * 60);
        auto x = noise (n, 1.0, 12);
        std::vector<float> L = x, R = noise (n, 1.0, 13);
        long s = 0; bool finite = true; double peak = 0.0; double ppq = 0.0;
        const auto t0 = std::chrono::steady_clock::now();
        int b = 0;
        while (s < n)
        {
            const int len = (int) std::min<long> (n - s, 1 + g() % 2048);
            Params p;
            p.bands = (b / 50) % 2 ? 16 : 8; p.manual = (b / 70) % 2;
            p.fmin = 20.0 + g() % 2000; p.fmax = 1000.0 + g() % 19000; p.depth = (g() % 101) / 100.0; p.mix = (g() % 101) / 100.0;
            p.outGain = std::pow (10.0, ((int) (g() % 37) - 24) / 20.0); p.run = g() % 10 != 0;
            p.startQuant = (StartQuant) (g() % 3); p.refStart = g() & 1;
            Transport t; t.playing = g() % 20 != 0; t.hasPpq = true; t.bpm = 40.0 + g() % 260;
            if (g() % 50 == 0) ppq = (g() % 1000) / 7.0;
            t.ppq = ppq; t.barQ = 3.0 + g() % 4;
            if (g() % 200 == 0) { r[(size_t) (g() % 16)].times.size = 0; e.setRows (r); }
            float* io[2] = { L.data() + s, R.data() + s };
            e.process (io, 2, len, p, t);
            ppq += len * t.bpm / (60.0 * sr);
            s += len; ++b;
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        for (long i = 0; i < n; ++i) { finite = finite && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]);
                                      peak = std::max (peak, (double) std::max (std::abs (L[(size_t) i]), std::abs (R[(size_t) i]))); }
        check (finite && peak <= 1.0, "60 s con parametri, blocchi (1..2048), tempi e salti casuali: uscita finita, picco " + f (peak, 3));
        std::printf ("     tempo di calcolo: %.2f s per 60 s stereo (%.1f%% del tempo reale)\n", secs, 100.0 * secs / 60.0);
    }
    {
        // costo con 16 bande a 48 kHz, blocchi di 64
        Engine e; e.prepare (48000.0, 2); e.setRows (openRows());
        auto x = noise (48000 * 20, 0.5, 14);
        Params p; p.bands = 16;
        const auto t0 = std::chrono::steady_clock::now();
        run (e, x, x, p, Host { 48000.0, 64 });
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     16 bande, 48 kHz, blocchi di 64: %.1f%% del tempo reale\n", 100.0 * secs / 20.0);
    }

    std::printf ("\n%s (%d controlli falliti)\n", failures == 0 ? "TUTTI I TEST PASSATI" : "CI SONO ERRORI", failures);
    return failures == 0 ? 0 : 1;
}
