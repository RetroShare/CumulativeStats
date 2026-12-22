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

} // namespace

CumulativeStatsStore::CumulativeStatsStore()
	: p3Config(), mStatsMtx("CumulativeStatsStore")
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
	}
	IndicateConfigChanged(RsConfigMgr::CheckPriority::SAVE_NOW);
}

RsSerialiser *CumulativeStatsStore::setupSerialiser()
{
	RsSerialiser *serialiser = new RsSerialiser;
	serialiser->addSerialType(new RsTrafficStatsSerialiser);
	return serialiser;
}

bool CumulativeStatsStore::saveList(bool& cleanup, std::list<RsItem*>& items)
{
	cleanup = true; // the caller deletes the item

	RsTrafficStatsConfigItem *item = new RsTrafficStatsConfigItem;
	item->peerStats = peerStats(false);
	item->serviceStats = serviceStats(false);
	items.push_back(item);
	return true;
}

bool CumulativeStatsStore::loadList(std::list<RsItem*>& items)
{
	RS_STACK_MUTEX(mStatsMtx);

	for (RsItem *item : items)
	{
		if (RsTrafficStatsConfigItem *stats = dynamic_cast<RsTrafficStatsConfigItem*>(item))
		{
			mSavedPeers = stats->peerStats;
			mSavedServices = stats->serviceStats;
		}
		delete item;
	}
	items.clear();
	return true;
}
