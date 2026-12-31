/*******************************************************************************
 * CumulativeStatsStore.cpp                                                    *
 *                                                                             *
 * Copyright (C) 2026                                                          *
 *                                                                             *
 * This program is free software: you can redistribute it and/or modify        *
 * it under the terms of the GNU Affero General Public License as              *
 * published by the Free Software Foundation, either version 3 of the          *
 * License, or (at your option) any later version.                             *
 *                                                                             *
 * This program is distributed in the hope that it will be useful,             *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the                *
 * GNU Affero General Public License for more details.                         *
 *                                                                             *
 * You should have received a copy of the GNU Affero General Public License    *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.       *
 *                                                                             *
 *******************************************************************************/

#include "CumulativeStatsStore.h"

#include <algorithm>
#include <ctime>
#include <cstdlib>
#include <string>

#include "rsitems/rsconfigitems.h"
#include "rsitems/rstrafficstatsitems.h"

namespace {

void addTraffic(RsCumulativeTrafficStats& stats, uint64_t in, uint64_t out, uint32_t countIn, uint32_t countOut)
{
	const rstime_t now = time(nullptr);

	stats.bytesIn += in;
	stats.bytesOut += out;
	stats.countIn += countIn;
	stats.countOut += countOut;
	if (stats.firstSeen == 0) stats.firstSeen = now;
	stats.lastSeen = now;
}

template<class MAP> MAP merged(const MAP& a, const MAP& b)
{
	MAP result(a);
	for (const auto& entry : b) result[entry.first] += entry.second;
	return result;
}

// Bytes added since the previous sample. A lower value means the counter restarted.
uint64_t increase(uint64_t current, uint64_t previous)
{
	return current >= previous ? current - previous : current;
}

// Names of the turtle totals in the configuration
const struct { const char *key; double TurtleTotals::*value; } TURTLE_KEYS[] = {
	{ "TURTLE_DATA_IN",      &TurtleTotals::dataIn },
	{ "TURTLE_DATA_OUT",     &TurtleTotals::dataOut },
	{ "TURTLE_FORWARDED",    &TurtleTotals::forwarded },
	{ "TURTLE_REQUESTS_IN",  &TurtleTotals::requestsIn },
	{ "TURTLE_REQUESTS_OUT", &TurtleTotals::requestsOut },
};

const char *LIFETIME_START_KEY = "LIFETIME_START";

} // namespace

TurtleTotals& TurtleTotals::operator+=(const TurtleTotals& other)
{
	for (const auto& entry : TURTLE_KEYS)
		this->*entry.value += other.*entry.value;
	return *this;
}

bool TurtleTotals::isEmpty() const
{
	for (const auto& entry : TURTLE_KEYS)
		if (this->*entry.value > 0) return false;
	return true;
}

CumulativeStatsStore::CumulativeStatsStore()
	: p3Config(), mStatsMtx("CumulativeStatsStore"), mLifetimeStart(time(nullptr))
{
}

void CumulativeStatsStore::sample()
{
	if (!rsConfig) return;

	std::map<RsPeerId, RsConfigDataRates> rates;
	rsConfig->getAllBandwidthRates(rates);
	addPeerCounters(rates);

	std::list<RSTrafficClue> out, in;
	rsConfig->getTrafficInfo(out, in);
	addTrafficClues(out, in);
}

void CumulativeStatsStore::addPeerCounters(const std::map<RsPeerId, RsConfigDataRates>& rates)
{
	bool changed = false;
	{
		RS_STACK_MUTEX(mStatsMtx);

		for (const auto& entry : rates)
		{
			const RsConfigDataRates& r = entry.second;

			// Not filled in yet: happens for some seconds after a friend connects.
			// This is not a counter restart, so keep the last known values.
			if (r.mTotalIn == 0 && r.mTotalOut == 0) continue;

			Counters& last = mLastCounters[entry.first];
			const uint64_t in = increase(r.mTotalIn, last.in);
			const uint64_t out = increase(r.mTotalOut, last.out);
			last.in = r.mTotalIn;
			last.out = r.mTotalOut;

			if (in == 0 && out == 0) continue;

			addTraffic(mSessionPeers[entry.first], in, out, 0, 0);
			changed = true;
		}
	}
	if (changed) IndicateConfigChanged(RsConfigMgr::CheckPriority::SAVE_LESS);
}

void CumulativeStatsStore::addTrafficClues(const std::list<RSTrafficClue>& out, const std::list<RSTrafficClue>& in)
{
	bool changed = false;
	{
		RS_STACK_MUTEX(mStatsMtx);

		// libretroshare keeps returning a friend's last chunk until newer traffic
		// replaces it. The time stamp tells whether it was counted already.
		std::map<RsPeerId, rstime_t> newest;
		for (const auto& clue : out) newest[clue.peer_id] = std::max(newest[clue.peer_id], clue.TS);
		for (const auto& clue : in)  newest[clue.peer_id] = std::max(newest[clue.peer_id], clue.TS);

		auto isNew = [&](const RSTrafficClue& clue)
		{
			auto it = mLastChunk.find(clue.peer_id);
			return it == mLastChunk.end() || newest[clue.peer_id] > it->second;
		};

		for (const auto& clue : out)
			if (isNew(clue)) { addTraffic(mSessionServices[clue.service_id], 0, clue.size, 0, clue.count); changed = true; }
		for (const auto& clue : in)
			if (isNew(clue)) { addTraffic(mSessionServices[clue.service_id], clue.size, 0, clue.count, 0); changed = true; }

		for (const auto& entry : newest)
		{
			rstime_t& last = mLastChunk[entry.first];
			last = std::max(last, entry.second);
		}
	}
	if (changed) IndicateConfigChanged(RsConfigMgr::CheckPriority::SAVE_LESS);
}

CumulativeStatsStore::PeerStats CumulativeStatsStore::peerStats(bool sessionOnly) const
{
	RS_STACK_MUTEX(mStatsMtx);
	return sessionOnly ? mSessionPeers : merged(mSavedPeers, mSessionPeers);
}

CumulativeStatsStore::ServiceStats CumulativeStatsStore::serviceStats(bool sessionOnly) const
{
	RS_STACK_MUTEX(mStatsMtx);
	return sessionOnly ? mSessionServices : merged(mSavedServices, mSessionServices);
}

TurtleTotals CumulativeStatsStore::turtleTotals(bool sessionOnly) const
{
	RS_STACK_MUTEX(mStatsMtx);

	TurtleTotals totals = mSessionTurtle;
	if (!sessionOnly) totals += mSavedTurtle;
	return totals;
}

void CumulativeStatsStore::addTurtleTraffic(const TurtleTotals& traffic)
{
	if (traffic.isEmpty()) return;
	{
		RS_STACK_MUTEX(mStatsMtx);
		mSessionTurtle += traffic;
	}
	IndicateConfigChanged(RsConfigMgr::CheckPriority::SAVE_LESS);
}

rstime_t CumulativeStatsStore::lifetimeStart() const
{
	RS_STACK_MUTEX(mStatsMtx);
	return mLifetimeStart;
}

void CumulativeStatsStore::clear()
{
	{
		RS_STACK_MUTEX(mStatsMtx);

		// mLastCounters and mLastChunk are kept, otherwise the traffic just
		// cleared would be counted again by the next sample.
		mSavedPeers.clear();
		mSessionPeers.clear();
		mSavedServices.clear();
		mSessionServices.clear();
		mSavedTurtle = TurtleTotals();
		mSessionTurtle = TurtleTotals();
		mLifetimeStart = time(nullptr);
	}
	IndicateConfigChanged(RsConfigMgr::CheckPriority::SAVE_NOW);
}

RsSerialiser *CumulativeStatsStore::setupSerialiser()
{
	RsSerialiser *serialiser = new RsSerialiser;
	serialiser->addSerialType(new RsTrafficStatsSerialiser);
	serialiser->addSerialType(new RsGeneralConfigSerialiser);
	return serialiser;
}

bool CumulativeStatsStore::saveList(bool& cleanup, std::list<RsItem*>& items)
{
	cleanup = true; // the caller deletes the items

	RsTrafficStatsConfigItem *item = new RsTrafficStatsConfigItem;
	item->peerStats = peerStats(false);
	item->serviceStats = serviceStats(false);
	items.push_back(item);

	const TurtleTotals turtle = turtleTotals(false);
	RsConfigKeyValueSet *values = new RsConfigKeyValueSet;
	for (const auto& entry : TURTLE_KEYS)
	{
		RsTlvKeyValue kv;
		kv.key = entry.key;
		kv.value = std::to_string((unsigned long long)(turtle.*entry.value));
		values->tlvkvs.pairs.push_back(kv);
	}

	RsTlvKeyValue start;
	start.key = LIFETIME_START_KEY;
	start.value = std::to_string((long long)lifetimeStart());
	values->tlvkvs.pairs.push_back(start);

	items.push_back(values);
	return true;
}

bool CumulativeStatsStore::loadList(std::list<RsItem*>& items)
{
	RS_STACK_MUTEX(mStatsMtx);

	rstime_t start = 0;

	for (RsItem *item : items)
	{
		if (RsTrafficStatsConfigItem *stats = dynamic_cast<RsTrafficStatsConfigItem*>(item))
		{
			mSavedPeers = stats->peerStats;
			mSavedServices = stats->serviceStats;
		}
		else if (RsConfigKeyValueSet *values = dynamic_cast<RsConfigKeyValueSet*>(item))
		{
			for (const RsTlvKeyValue& kv : values->tlvkvs.pairs)
			{
				if (kv.key == LIFETIME_START_KEY)
					start = std::strtoll(kv.value.c_str(), nullptr, 10);

				for (const auto& entry : TURTLE_KEYS)
					if (kv.key == entry.key)
						mSavedTurtle.*entry.value = (double)std::strtoull(kv.value.c_str(), nullptr, 10);
			}
		}
		delete item;
	}
	items.clear();

	// Saved by an older version of the plugin: use the oldest recorded traffic
	if (start <= 0)
	{
		start = mLifetimeStart;
		for (const auto& entry : mSavedPeers)
			if (entry.second.firstSeen > 0) start = std::min(start, entry.second.firstSeen);
		for (const auto& entry : mSavedServices)
			if (entry.second.firstSeen > 0) start = std::min(start, entry.second.firstSeen);
	}
	mLifetimeStart = start;
	return true;
}
