/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BotReplyAggregator.h"

#include <algorithm>
#include <sstream>

void BotReplyAggregator::Round::Touch(uint32 nowMs)
{
    if (!active)
    {
        active = true;
        startMs = nowMs;
    }

    lastMs = nowMs;
}

void BotReplyAggregator::Round::Add(Bot const& bot, std::string const& text)
{
    auto bucket = std::find_if(buckets.begin(), buckets.end(), [&](Bucket const& b) { return b.text == text; });
    if (bucket == buckets.end())
    {
        buckets.push_back({text, {bot}});
        return;
    }

    if (std::none_of(bucket->bots.begin(), bucket->bots.end(), [&](Bot const& b) { return b.first == bot.first; }))
        bucket->bots.push_back(bot);
}

bool BotReplyAggregator::Round::IsReady(uint32 nowMs, uint32 quietMs, uint32 maxMs) const
{
    // Unsigned subtraction stays correct when the millisecond clock wraps.
    return active && (nowMs - lastMs >= quietMs || nowMs - startMs >= maxMs);
}

void BotReplyAggregator::MarkAsked(Bot const& bot, uint32 nowMs)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _replies.Touch(nowMs);
    _replies.asked[bot.first] = bot.second;
    // A new command needs a new answer.
    _replies.answered.erase(bot.first);
}

void BotReplyAggregator::MarkAnswered(uint64 botGuid, uint32 nowMs)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_replies.active || !_replies.asked.count(botGuid))
        return;

    _replies.Touch(nowMs);
    _replies.answered.insert(botGuid);
}

bool BotReplyAggregator::AddReply(Bot const& bot, std::string const& text, uint32 nowMs)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_replies.active || !_replies.asked.count(bot.first))
        return false;

    _replies.Touch(nowMs);
    _replies.answered.insert(bot.first);
    _replies.Add(bot, text);
    return true;
}

void BotReplyAggregator::AddNotice(Bot const& bot, std::string const& text, uint32 nowMs)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _notices.Touch(nowMs);
    _notices.Add(bot, text);
}

bool BotReplyAggregator::HasReadyNotices(uint32 nowMs)
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _notices.IsReady(nowMs, NoticeQuietMs, NoticeMaxMs);
}

std::vector<BotReplyLine> BotReplyAggregator::Collect(uint32 nowMs, std::vector<Bot> const& groupBots)
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::vector<BotReplyLine> lines;

    // The settle time lets the last bot add each line of an answer that has more than one line.
    bool const allAnswered = _replies.active && !_replies.asked.empty() &&
                             _replies.answered.size() == _replies.asked.size() &&
                             nowMs - _replies.lastMs >= ReplySettleMs;
    if (allAnswered || _replies.IsReady(nowMs, ReplyQuietMs, ReplyMaxMs))
    {
        AppendLines(lines, _replies, _replies.asked);
        _replies = Round();
    }

    if (_notices.IsReady(nowMs, NoticeQuietMs, NoticeMaxMs))
    {
        std::map<uint64, std::string> population(groupBots.begin(), groupBots.end());
        for (Bucket const& bucket : _notices.buckets)
            population.insert(bucket.bots.begin(), bucket.bots.end());

        AppendLines(lines, _notices, population);
        _notices = Round();
    }

    return lines;
}

void BotReplyAggregator::AppendLines(std::vector<BotReplyLine>& lines, Round const& round,
                                     std::map<uint64, std::string> const& population)
{
    for (Bucket const& bucket : round.buckets)
    {
        std::size_t const count = bucket.bots.size();
        if (count == 1)
        {
            lines.push_back({bucket.bots.front().first, bucket.bots.front().second, bucket.text});
            continue;
        }

        std::ostringstream out;
        if (count * 2 > population.size())
        {
            out << count << "/" << population.size() << " bots: " << bucket.text;

            std::vector<std::string> others;
            for (auto const& member : population)
            {
                uint64 const guid = member.first;
                if (std::none_of(bucket.bots.begin(), bucket.bots.end(), [guid](Bot const& b) { return b.first == guid; }))
                    others.push_back(member.second);
            }

            if (!others.empty())
                out << " (not: " << JoinNames(others) << ")";
        }
        else
        {
            std::vector<std::string> names;
            for (Bot const& bot : bucket.bots)
                names.push_back(bot.second);

            out << JoinNames(names) << ": " << bucket.text;
        }

        lines.push_back({0, "", out.str()});
    }
}

std::string BotReplyAggregator::JoinNames(std::vector<std::string> names)
{
    std::sort(names.begin(), names.end());

    std::ostringstream out;
    for (std::size_t i = 0; i < names.size() && i < MaxNames; ++i)
        out << (i ? ", " : "") << names[i];

    if (names.size() > MaxNames)
        out << " and " << names.size() - MaxNames << " more";

    return out.str();
}
