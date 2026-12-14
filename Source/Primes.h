#pragma once
#include <algorithm>
#include <array>
#include <numeric>
#include <random>
#include <vector>

namespace primes
{
constexpr int maxMs = 1999;
constexpr int numVoices = 6;

constexpr bool isPrime (int n)
{
    if (n < 2) return false;
    for (int d = 2; d * d <= n; ++d)
        if (n % d == 0) return false;
    return true;
}

constexpr int countPrimes()
{
    int c = 0;
    for (int n = 2; n <= maxMs; ++n)
        if (isPrime (n)) ++c;
    return c;
}

constexpr int numPrimes = countPrimes();
static_assert (numPrimes == 303);

// Prime delay times in ms; the Time parameter is an index into this table.
constexpr std::array<int, numPrimes> table = []
{
    std::array<int, numPrimes> t {};
    int i = 0;
    for (int n = 2; n <= maxMs; ++n)
        if (isPrime (n)) t[(size_t) i++] = n;
    return t;
}();

// Index of the smallest prime >= ms (clamped to the table).
constexpr int indexAtOrAbove (int ms)
{
    for (int i = 0; i < numPrimes; ++i)
        if (table[(size_t) i] >= ms) return i;
    return numPrimes - 1;
}

// Index of the largest prime <= ms (clamped to the table).
constexpr int indexAtOrBelow (int ms)
{
    for (int i = numPrimes - 1; i >= 0; --i)
        if (table[(size_t) i] <= ms) return i;
    return 0;
}

// First index not in `taken`, searching from idx in `dir` (+1/-1), then the other way.
template <typename Container>
int nextFree (int idx, int dir, const Container& taken)
{
    auto used = [&] (int i) { return std::find (taken.begin(), taken.end(), i) != taken.end(); };
    dir = dir < 0 ? -1 : 1;
    for (int d : { dir, -dir })
        for (int i = idx; i >= 0 && i < numPrimes; i += d)
            if (! used (i)) return i;
    return idx;
}

// numVoices distinct prime indices between minMs and maxMs (range widened if it holds too few primes).
template <typename Rng>
std::array<int, numVoices> scatter (int minMs, int maxMsIn, Rng& rng)
{
    int lo = indexAtOrAbove (std::min (minMs, maxMsIn));
    int hi = indexAtOrBelow (std::max (minMs, maxMsIn));
    while (hi - lo + 1 < numVoices)
    {
        if (hi < numPrimes - 1) ++hi;
        else --lo;
    }

    std::vector<int> pool ((size_t) (hi - lo + 1));
    std::iota (pool.begin(), pool.end(), lo);
    std::shuffle (pool.begin(), pool.end(), rng);

    std::array<int, numVoices> out {};
    std::copy_n (pool.begin(), numVoices, out.begin());
    std::sort (out.begin(), out.end());
    return out;
}
} // namespace primes
