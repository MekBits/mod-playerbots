/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BOTREPLYAGGREGATOR_H
#define PLAYERBOTS_BOTREPLYAGGREGATOR_H

#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Define.h"

// One line for the player: a whisper from one bot, or a system line when whisperFrom is 0.
struct BotReplyLine
{
    uint64 whisperFrom = 0;
    std::string whisperName;
    std::string text;
};

// Collects the whispers that the bots of one player send and joins equal texts into one line.
// Bots call the class from their map threads, so each public function locks the mutex.
class BotReplyAggregator
{
public:
    using Bot = std::pair<uint64, std::string>;  // raw GUID and name

    static constexpr uint32 ReplySettleMs = 100;
    static constexpr uint32 ReplyQuietMs = 700;
    static constexpr uint32 ReplyMaxMs = 3000;
    static constexpr uint32 NoticeQuietMs = 2000;
    static constexpr uint32 NoticeMaxMs = 6000;
    static constexpr std::size_t MaxNames = 10;

    // The bot received a command in a group channel. The round waits for its answer.
    void MarkAsked(Bot const& bot, uint32 nowMs);
    // The asked bot answered without a text for the round, for example with an error line.
    void MarkAnswered(uint64 botGuid, uint32 nowMs);
    // Takes the answer of an asked bot. Returns false when no command asked the bot: the bot then whispers.
    bool AddReply(Bot const& bot, std::string const& text, uint32 nowMs);
    // Takes a whisper that no command asked for.
    void AddNotice(Bot const& bot, std::string const& text, uint32 nowMs);
    // True when Collect needs the bots of the group to count the notices.
    bool HasReadyNotices(uint32 nowMs);
    // Returns the lines of each round that ended. groupBots are the bots of the player in the group of the player.
    std::vector<BotReplyLine> Collect(uint32 nowMs, std::vector<Bot> const& groupBots);

private:
    struct Bucket
    {
        std::string text;
        std::vector<Bot> bots;
    };

    struct Round
    {
        bool active = false;
        uint32 startMs = 0;
        uint32 lastMs = 0;
        std::map<uint64, std::string> asked;
        std::set<uint64> answered;
        std::vector<Bucket> buckets;

        void Touch(uint32 nowMs);
        void Add(Bot const& bot, std::string const& text);
        bool IsReady(uint32 nowMs, uint32 quietMs, uint32 maxMs) const;
    };

    static void AppendLines(std::vector<BotReplyLine>& lines, Round const& round,
                            std::map<uint64, std::string> const& population);
    static std::string JoinNames(std::vector<std::string> names);

    std::mutex _mutex;
    Round _replies;
    Round _notices;
};

#endif
