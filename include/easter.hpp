// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_EASTER_HPP
#define LCPROJECTS_TSUBAKI_EASTER_HPP

#include <array>
#include <random>
#include <string_view>

namespace tsubaki
{
#define EASTER_SENTENCE_LIST(X)                                                \
    X("Who cares about music? Who cares about words?")                         \
    X("We have all the time that we've spent together.")                       \
    X("So why do the stars look so bright tonight?")                           \
    X("The scent of the music room in his hair.")                              \
    X("I wish we could live in this moment forever.")                          \
    X("The boy I took for granted would always be by my side.")                \
    X("I'm such an idiot.")                                                    \
    X("I was the only one not stepping forward.")                              \
    X("And you... have no choice but to love me.")                             \
    X("You do too have a soul.")                                               \
    X("I'll stay by your side forever.")                                       \
    X("Don't go thinking you can ever be alone!")

constexpr const std::array easter_sentences = {
#define GEN_EASTER_SENTENCE_ARRAY(str) std::string_view(str),
    EASTER_SENTENCE_LIST(GEN_EASTER_SENTENCE_ARRAY)
#undef GEN_EASTER_SENTENCE_ARRAY
};

inline static std::string_view easter_pick_sentence()
{
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<> distrib(
        0, static_cast<int>(easter_sentences.size() - 1));
    return easter_sentences.at(distrib(gen));
}
} // namespace tsubaki

#endif