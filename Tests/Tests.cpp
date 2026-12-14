// Self-check for the prime logic and DelayVoice stability. Exits non-zero on failure.
#include "DelayVoice.h"
#include "Primes.h"
#include <cstdio>
#include <set>

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void testPrimes()
{
    CHECK (primes::table.front() == 2 && primes::table.back() == 1999);
    for (int p : primes::table) CHECK (primes::isPrime (p));

    const int i97 = primes::indexAtOrAbove (97);
    CHECK (primes::table[(size_t) i97] == 97);
    std::vector<int> taken { i97, i97 + 1 };
    CHECK (primes::nextFree (i97, +1, taken) == i97 + 2);
    CHECK (primes::nextFree (i97 + 1, -1, taken) == i97 - 1);
    std::vector<int> top { primes::numPrimes - 1 };
    CHECK (primes::nextFree (primes::numPrimes - 1, +1, top) == primes::numPrimes - 2); // wraps direction at the edge

    std::mt19937 rng (1);
    for (int run = 0; run < 200; ++run)
    {
        auto s = primes::scatter (20, 400, rng);
        CHECK (std::set<int> (s.begin(), s.end()).size() == 6);
        for (int idx : s) CHECK (primes::table[(size_t) idx] >= 20 && primes::table[(size_t) idx] <= 400);
    }
    auto narrow = primes::scatter (100, 102, rng); // only 2 primes in range: must widen, still distinct
    CHECK (std::set<int> (narrow.begin(), narrow.end()).size() == 6);
}

static void testVoice (DelayType type, bool pingPong)
{
    const double sr = 48000.0;
    DelayVoice v;
    VoiceParams p;
    p.type = type; p.timeMs = 97.0f; p.feedback = 1.1f; p.level = 1.0f; p.mod = 1.0f; p.drive = 1.0f; p.pingPong = pingPong;
    v.setParams (p);
    v.prepare (sr, 512);
    v.setParams (p);

    float peak = 0.0f;
    int firstEcho = -1;
    for (int n = 0; n < (int) sr * 10; ++n)
    {
        if (n % 512 == 0) v.setParams (p);
        float l, r;
        v.process (n == 0 ? 1.0f : 0.0f, l, r);
        CHECK (std::isfinite (l) && std::isfinite (r));
        if (! std::isfinite (l)) return;
        if (firstEcho < 0 && std::abs (l) + std::abs (r) > 0.05f) firstEcho = n;
        peak = std::max ({ peak, std::abs (l), std::abs (r) });
    }
    CHECK (peak < 1.5f); // 110% feedback must saturate, not blow up

    if (type == DelayType::Digital && ! pingPong) // clean digital: echo lands on the prime
        CHECK (std::abs (firstEcho - (int) (0.097 * sr)) <= 2);
}

int main()
{
    testPrimes();
    for (auto t : { DelayType::Digital, DelayType::BBD, DelayType::Tape })
        for (bool pp : { false, true })
            testVoice (t, pp);
    std::printf (failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
