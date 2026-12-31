/*******************************************************************************
 * CumulativeStatsStore.h                                                      *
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

#pragma once

#include <map>
#include <list>

#include <retroshare/rsconfig.h>
#include <retroshare/rsids.h>
#include "pqi/p3cfgmgr.h"
#include "util/rsthreads.h"

/// Bytes transferred by the turtle router
struct TurtleTotals
{
	double dataIn = 0;
	double dataOut = 0;
	double forwarded = 0;
	double requestsIn = 0;
	double requestsOut = 0;

	TurtleTotals& operator+=(const TurtleTotals& other);
	bool isEmpty() const;
};

/**
 * Collects the traffic totals shown by the plugin and saves them in the
 * (encrypted) RetroShare configuration.
 *
 * rsConfig->getCumulativeTraffic*() is deliberately not used: each call adds the
 * most recent one-second chunk again, so its result depends on how often, and by
 * how many callers, it is polled.
 *
 * - Friends:  differences of the byte counters kept by the connections.
 * - Services: one-second traffic chunks, each one counted only once.
 * - Turtle:   added up by TurtleStatsWidget from the speeds of the turtle router.
 */
class CumulativeStatsStore : public p3Config
{
public:
	/// Chunks are visible for about one second, so sample faster than that.
	static const int SAMPLE_PERIOD_MS = 500;

	typedef std::map<RsPeerId, RsCumulativeTrafficStats> PeerStats;
	typedef std::map<uint16_t, RsCumulativeTrafficStats> ServiceStats;

	CumulativeStatsStore();

	/// Fetch new traffic from libretroshare. To be called every SAMPLE_PERIOD_MS.
	void sample();

	/// sessionOnly: traffic since RetroShare started, otherwise including past sessions
	PeerStats peerStats(bool sessionOnly) const;
	ServiceStats serviceStats(bool sessionOnly) const;
	TurtleTotals turtleTotals(bool sessionOnly) const;

	void addTurtleTraffic(const TurtleTotals& traffic);

	/// Start of the lifetime statistics: the last clear, or the first use of the plugin
	rstime_t lifetimeStart() const;

	void clear();

	// The two halves of sample()
	void addPeerCounters(const std::map<RsPeerId, RsConfigDataRates>& rates);
	void addTrafficClues(const std::list<RSTrafficClue>& out, const std::list<RSTrafficClue>& in);

protected:
	// p3Config
	RsSerialiser *setupSerialiser() override;
	bool saveList(bool& cleanup, std::list<RsItem*>& items) override;
	bool loadList(std::list<RsItem*>& items) override;

private:
	struct Counters { uint64_t in = 0; uint64_t out = 0; };

	mutable RsMutex mStatsMtx;

	PeerStats mSavedPeers, mSessionPeers;          // saved: from previous sessions
	ServiceStats mSavedServices, mSessionServices;
	TurtleTotals mSavedTurtle, mSessionTurtle;
	rstime_t mLifetimeStart;

	std::map<RsPeerId, Counters> mLastCounters;    // last connection counters seen
	std::map<RsPeerId, rstime_t> mLastChunk;       // newest chunk already counted
};
