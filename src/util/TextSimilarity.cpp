// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "util/TextSimilarity.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace chatterino {
namespace {

using Bigram = std::uint32_t;

Bigram bigramAt(QStringView text, qsizetype index)
{
    const auto first = static_cast<std::uint32_t>(text.at(index).unicode());
    const auto second =
        static_cast<std::uint32_t>(text.at(index + 1).unicode());
    return first | (second << 16);
}

float diceCounted(QStringView a, QStringView b)
{
    if (a.isEmpty() && b.isEmpty())
    {
        return 1.F;
    }
    if (a.isEmpty() || b.isEmpty() || a.size() < 2 || b.size() < 2)
    {
        return 0.F;
    }
    if (a == b)
    {
        return 1.F;
    }

    std::unordered_map<Bigram, int> counts;
    counts.reserve(static_cast<size_t>(a.size()));
    for (qsizetype i = 0; i < a.size() - 1; ++i)
    {
        counts[bigramAt(a, i)] += 1;
    }

    int shared = 0;
    for (qsizetype i = 0; i < b.size() - 1; ++i)
    {
        const auto part = bigramAt(b, i);
        auto it = counts.find(part);
        if (it != counts.end() && it->second > 0)
        {
            ++shared;
            --it->second;
        }
    }

    return (2.F * static_cast<float>(shared)) /
           static_cast<float>(a.size() + b.size() - 2);
}

float diceUnique(QStringView a, QStringView b)
{
    if (a.isEmpty() && b.isEmpty())
    {
        return 1.F;
    }
    if (a.isEmpty() || b.isEmpty() || a.size() < 2 || b.size() < 2)
    {
        return 0.F;
    }
    if (a == b)
    {
        return 1.F;
    }

    std::unordered_set<Bigram> setA;
    std::unordered_set<Bigram> setB;
    setA.reserve(static_cast<size_t>(a.size()));
    setB.reserve(static_cast<size_t>(b.size()));
    for (qsizetype i = 0; i < a.size() - 1; ++i)
    {
        setA.insert(bigramAt(a, i));
    }

    int shared = 0;
    for (qsizetype i = 0; i < b.size() - 1; ++i)
    {
        const auto part = bigramAt(b, i);
        if (setB.insert(part).second && setA.contains(part))
        {
            ++shared;
        }
    }

    const auto total = static_cast<float>(setA.size() + setB.size());
    if (total <= 0.F)
    {
        return 0.F;
    }
    return (2.F * static_cast<float>(shared)) / total;
}

float lengthSimilarity(QStringView a, QStringView b)
{
    const auto left = std::min(a.size(), b.size());
    const auto right = std::max(a.size(), b.size());
    if (right <= 0)
    {
        return 1.F;
    }
    return (static_cast<float>(left) / static_cast<float>(right)) + 0.2F;
}

}  // namespace

QString normalizeForSimilarity(const QString &text, const QString &ignoredChars)
{
    QString out;
    out.reserve(text.size());
    for (const QChar ch : text)
    {
        if (ch.isSpace())
        {
            continue;
        }
        if (!ignoredChars.isEmpty() && ignoredChars.contains(ch))
        {
            continue;
        }
        out.append(ch);
    }
    return out;
}

float textSimilarity(QStringView a, QStringView b, SimilarityMethod method,
                     float minimum)
{
    if (a.isEmpty() && b.isEmpty())
    {
        return 1.F;
    }

    float score = 0.F;
    if (method == SimilarityMethod::DiceUniqueBigrams)
    {
        score = diceUnique(a, b);
    }
    else if (lengthSimilarity(a, b) >= minimum)
    {
        score = diceCounted(a, b);
    }

    return score >= minimum ? score : 0.F;
}

}  // namespace chatterino
