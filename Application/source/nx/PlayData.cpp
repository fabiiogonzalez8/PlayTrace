#include <algorithm>
#include <filesystem>
#include <fstream>
#include <future>
#include <ctime>
#include <limits>
#include <map>
#include <sstream>
#include "nlohmann/json.hpp"
#include "nx/Backup.hpp"
#include "nx/Library.hpp"
#include "nx/PlayData.hpp"
#include "utils/NX.hpp"
#include "utils/Time.hpp"

// Files written by the plugin
#define TRACKED_CURRENT "/switch/NX-Activity-Log/current.tsv"
#define TRACKED_SESSIONS "/switch/NX-Activity-Log/sessions.tsv"

// Maximum number of entries to process in one iteration
#define MAX_PROCESS_ENTRIES 1000

namespace NX {
    std::vector<PD_Session> PlayData::getPDSessions(TitleID titleID, AccountUid userID, u64 start_ts, u64 end_ts) {
        // Break each "session" apart and keep if matching titleID and userID
        std::vector<PD_Session> sessions;
        size_t a = 0;
        while (a < this->events.size()) {
            if (this->events[a]->eventType == Applet_Launch) {
                // Find end of session (or start of next session if switch crashed before exit)
                size_t s = a;
                bool time_c = false;
                bool titleID_c = false;
                if (titleID == 0 || this->events[a]->titleID == titleID) {
                    titleID_c = true;
                }
                bool userID_c = false;

                a++;
                bool end = false;
                while (a < this->events.size() && !end) {
                    // Check if every event is in the required range
                    if (this->events[a]->clockTimestamp >= start_ts && this->events[a]->clockTimestamp <= end_ts) {
                        time_c = true;
                    }
                    // Also check if there is an event prior to event and after
                    if (a > s) {
                        if (this->events[a]->clockTimestamp > end_ts && this->events[a-1]->clockTimestamp < start_ts) {
                            time_c = true;
                        }
                    }

                    switch (this->events[a]->eventType) {
                        // Check userID whenever account event encountered
                        case Account_Active:
                        case Account_Inactive:
                            if (this->events[a]->userID == userID) {
                                userID_c = true;
                            }
                            break;

                        // Exit indicates end of session
                        case Applet_Exit:
                            if (time_c && titleID_c && userID_c) {
                                struct PD_Session st;
                                st.index = s;
                                st.num = a - s + 1;
                                sessions.push_back(st);
                            }
                            end = true;
                            break;

                        // Encountering another launch also indicates end of session (due to crash)
                        case Applet_Launch:
                            if (time_c && titleID_c && userID_c) {
                                struct PD_Session st;
                                st.index = s;
                                st.num = a - s;
                                sessions.push_back(st);
                            }
                            end = true;
                            a--;
                            break;

                        default:
                            break;
                    }
                    a++;
                }

                // The last one may have no end: it crashed, or it's suspended under this app. (Nothing to show if it never lost focus)
                if (!end && time_c && titleID_c && userID_c && std::any_of(this->events.begin() + s, this->events.end(), [](PlayEvent * e) { return e->eventType == Applet_OutFocus; })) {
                    sessions.push_back({s, a - s});
                }
            } else {
                a++;
            }
        }

        return sessions;
    }

    RecentPlayStatistics * PlayData::countPlaytime(std::vector<PD_Session> sessions, u64 start_ts, u64 end_ts) {
        // Count playtime + launches
        RecentPlayStatistics * stats = new RecentPlayStatistics;
        stats->titleID = 0;
        stats->playtime = 0;
        stats->launches = 0;

        if (sessions.size() == 0) {
            return stats;
        }

        // Iterate over valid sessions to calculate statistics
        for (size_t i = 0; i < sessions.size(); i++) {
            stats->launches++;

            u64 last_ts = 0;
            u64 last_clock = 0;
            bool in_before = false;
            bool done = false;
            for (size_t j = sessions[i].index; j < sessions[i].index + sessions[i].num; j++) {
                if (done) {
                    break;
                }

                switch (this->events[j]->eventType) {
                    case Applet_Launch:
                        // Skip to first in focus event
                        while (j+1 < this->events.size()) {
                            if (this->events[j+1]->eventType != Applet_InFocus) {
                                j++;
                            } else {
                                break;
                            }
                        }
                    case Applet_Exit:
                    case Account_Active:
                    case Account_Inactive:
                        break;

                    case Applet_InFocus:
                        last_ts = this->events[j]->steadyTimestamp;
                        last_clock = this->events[j]->clockTimestamp;
                        in_before = false;
                        if (this->events[j]->clockTimestamp < start_ts) {
                            last_clock = start_ts;
                            in_before = true;
                        } else if (this->events[j]->clockTimestamp >= end_ts) {
                            done = true;
                        }
                        break;

                    case Applet_OutFocus:
                        if (this->events[j]->clockTimestamp >= end_ts) {
                            stats->playtime += (end_ts - last_clock);
                        } else if (this->events[j]->clockTimestamp >= start_ts) {
                            if (in_before) {
                                stats->playtime += (this->events[j]->clockTimestamp - last_clock);
                            } else {
                                stats->playtime += (this->events[j]->steadyTimestamp - last_ts);
                            }
                        }

                        // Move to last out focus (I don't know why the log has multiple)
                        while (j+1 < this->events.size()) {
                            if (this->events[j+1]->eventType == Applet_OutFocus) {
                                j++;
                            } else {
                                break;
                            }
                        }
                        break;
                }
            }
        }

        return stats;
    }

    PlayEventsAndSummaries PlayData::readPlayDataFromPdm() {
        PlayEventsAndSummaries ret;

        // Position of first event to read
        s32 offset = 0;
        // Total events read in iteration
        s32 total_read = 1;

        // Array to store read events
        PdmPlayEvent * pEvents = new PdmPlayEvent[MAX_PROCESS_ENTRIES];

        // Read all events
        while (total_read > 0) {
            Result rc = pdmqryQueryPlayEvent(offset, pEvents, MAX_PROCESS_ENTRIES, &total_read);
            if (R_SUCCEEDED(rc)) {
                // Set next read position to next event
                offset += total_read;

                // Process read events
                for (s32 i = 0; i < total_read; i++) {
                    PlayEvent * event;

                    // Populate PlayEvent based on event type
                    switch (pEvents[i].play_event_type) {
                        case PdmPlayEventType_Account:
                            // Ignore this event if type is 2
                            if (pEvents[i].event_data.account.type == 2) {
                                continue;
                            }
                            event = new PlayEvent{};
                            event->type = PlayEvent_Account;

                            // UserID words are wrong way around (why Nintendo?)
                            event->userID.uid[0] = pEvents[i].event_data.account.uid[0];
                            event->userID.uid[0] = (event->userID.uid[0] << 32) | pEvents[i].event_data.account.uid[1];
                            event->userID.uid[1] = (event->userID.uid[1] << 32) | pEvents[i].event_data.account.uid[2];
                            event->userID.uid[1] = (event->userID.uid[1] << 32) | pEvents[i].event_data.account.uid[3];

                            // Set account event type
                            switch (pEvents[i].event_data.account.type) {
                                case 0:
                                    event->eventType = Account_Active;
                                    break;
                                case 1:
                                    event->eventType = Account_Inactive;
                                    break;
                            }
                            break;

                        case PdmPlayEventType_Applet:
                            // Ignore this event based on log policy
                            if (pEvents[i].event_data.applet.log_policy != PdmPlayLogPolicy_All) {
                                continue;
                            }
                            event = new PlayEvent{};
                            event->type = PlayEvent_Applet;

                            // Join two halves of title ID
                            event->titleID = pEvents[i].event_data.applet.program_id[0];
                            event->titleID = (event->titleID << 32) | pEvents[i].event_data.applet.program_id[1];

                            // Set applet event type
                            switch (pEvents[i].event_data.applet.event_type) {
                                case PdmAppletEventType_Launch:
                                    event->eventType = Applet_Launch;
                                    break;
                                case PdmAppletEventType_Exit:
                                case PdmAppletEventType_Exit5:
                                case PdmAppletEventType_Exit6:
                                    event->eventType = Applet_Exit;
                                    break;
                                case PdmAppletEventType_InFocus:
                                    event->eventType = Applet_InFocus;
                                    break;
                                case PdmAppletEventType_OutOfFocus:
                                case PdmAppletEventType_OutOfFocus4:
                                    event->eventType = Applet_OutFocus;
                                    break;
                            }
                            break;

                        // Do nothing for other event types
                        default:
                            continue;
                            break;
                    }

                    // Set timestamps
                    event->clockTimestamp = pEvents[i].timestamp_user;
                    event->steadyTimestamp = pEvents[i].timestamp_steady;

                    // Add PlayEvent to vector
                    ret.first.push_back(event);
                }
            }
        }

        // Free memory allocated to array
        delete[] pEvents;

        return ret;
    }

    PlayEventsAndSummaries PlayData::readPlayDataFromImport() {
        PlayEventsAndSummaries ret;

        // Abort if no file
        if (!std::filesystem::exists("/switch/NX-Activity-Log/importedData.json")) {
            return ret;
        }

        // Read in file
        std::ifstream file("/switch/NX-Activity-Log/importedData.json");
        // (a damaged file must not keep the app from opening, and exceptions are off)
        nlohmann::json json = nlohmann::json::parse(file, nullptr, false);
        if (!json.is_object() || json["users"] == nullptr || json["importTimestamp"] == nullptr) {
            return ret;
        }

        this->importTimestamp = json["importTimestamp"];

        // Iterate over each user
        for (nlohmann::json user : json["users"]) {
            if (user["titles"] == nullptr) {
                continue;
            }

            // Iterate over each title
            for (nlohmann::json title : user["titles"]) {
                bool hasEntry = false;

                // Create events for title
                if (title["events"] != nullptr) {
                    for (nlohmann::json event : title["events"]) {
                        if (event["clockTimestamp"] != nullptr && event["steadyTimestamp"] != nullptr && event["type"] != nullptr) {
                            EventType type = static_cast<EventType>(event["type"]);

                            PlayEvent * evt = new PlayEvent{};
                            evt->type = (type == Account_Active || type == Account_Inactive ? PlayEvent_Account : PlayEvent_Applet);
                            evt->userID = {user["id"][0], user["id"][1]};
                            evt->titleID = title["id"];
                            evt->eventType = type;
                            evt->clockTimestamp = event["clockTimestamp"];
                            evt->steadyTimestamp = event["steadyTimestamp"];

                            hasEntry = true;
                            ret.first.push_back(evt);
                        }
                    }
                }

                // Create summary for title
                if (title["summary"] != nullptr) {
                    nlohmann::json summary = title["summary"];
                    if (summary["firstPlayed"] != nullptr && summary["lastPlayed"] != nullptr && summary["playtime"] != nullptr && summary["launches"] != nullptr) {
                        PlayStatistics * stats = new PlayStatistics;
                        stats->titleID = title["id"];
                        stats->firstPlayed = summary["firstPlayed"];
                        stats->lastPlayed = summary["lastPlayed"];
                        stats->playtime = summary["playtime"];
                        stats->launches = summary["launches"];

                        hasEntry = true;
                        ret.second.push_back(stats);
                    }
                }

                // Store data if entry added
                if (hasEntry) {
                    std::vector<std::pair<u64, std::string>>::iterator it = std::find_if(this->titles.begin(), this->titles.end(), [title](std::pair<u64, std::string> entry) {
                        return (title["id"] == entry.first);
                    });
                    if (it == this->titles.end()) {
                        this->titles.push_back(std::make_pair(title["id"], title["name"]));
                    }
                }
            }
        }

        return ret;
    }

    std::vector<PlayEvent *> PlayData::mergePlayEvents(std::vector<PlayEvent *> & one, std::vector<PlayEvent *> & two) {
        // (the second ones go first, as the title that is open now is the last of the first ones)
        std::vector<PlayEvent *> merged;

        for (PlayEvent * event : two) {
            std::vector<PlayEvent *>::iterator it = std::find_if(one.begin(), one.end(), [event](PlayEvent * pot) {
                return (event->type == pot->type && event->titleID == pot->titleID &&
                        event->eventType == pot->eventType && event->clockTimestamp == pot->clockTimestamp && event->steadyTimestamp == pot->steadyTimestamp);
            });

            // Copy event or delete if duplicate
            if (it == one.end()) {
                merged.push_back(event);
            } else {
                delete event;
            }
        }

        merged.insert(merged.end(), one.begin(), one.end());
        one.clear();
        two.clear();
        return merged;
    }

    PlayData::PlayData() {
        // Read in all data simultaneously
        std::future<PlayEventsAndSummaries> pdmThread = std::async(std::launch::async, [this]() -> PlayEventsAndSummaries {
            return this->readPlayDataFromPdm();
        });
        std::future<PlayEventsAndSummaries> impThread = std::async(std::launch::async, [this]() -> PlayEventsAndSummaries {
            return this->readPlayDataFromImport();
        });

        PlayEventsAndSummaries pdmData = pdmThread.get();
        PlayEventsAndSummaries impData = impThread.get();

        this->events = this->mergePlayEvents(pdmData.first, impData.first);
        this->summaries = impData.second;

        // What the plugin measured, then what can be told without it
        const u64 now = std::time(nullptr);
        const std::vector<Launch> launches = collectLaunches("", now);
        const std::vector<HostRun> runs = this->hostRuns(now);
        std::vector<TrackedSession> sessions = readTrackedSessions({TRACKED_SESSIONS, TRACKED_CURRENT});
        const std::vector<TrackedSession> told = sessionsFromLaunches(launches, runs, sessions);

        std::ostringstream log;
        log << "events " << this->events.size() << ", titles opened " << runs.size() << ", starts " << launches.size() << ", sessions by the plugin "
            << sessions.size() << ", by the starts " << told.size() << "\n";
        for (size_t i = launches.size() - std::min<size_t>(launches.size(), 30); i < launches.size(); i++) {
            log << "start " << launches[i].when << " " << launches[i].key << "\n";
        }
        for (size_t i = runs.size() - std::min<size_t>(runs.size(), 15); i < runs.size(); i++) {
            log << "title " << runs[i].start << "-" << runs[i].end << ", " << runs[i].focus.size() << " times on screen\n";
        }
        this->log = log.str();

        sessions.insert(sessions.end(), told.begin(), told.end());

        // And what a backup had that isn't here
        std::vector<std::pair<uint64_t, uint64_t>> logged;
        for (const HostRun & run : runs) {
            logged.push_back({run.start, run.end});
        }
        const std::vector<TrackedSession> restored = missingSessions(readTrackedSessions({RESTORED_FILE}), sessions, logged);
        sessions.insert(sessions.end(), restored.begin(), restored.end());
        std::stable_sort(sessions.begin(), sessions.end(), [](const TrackedSession & a, const TrackedSession & b) {
            return a.start() < b.start();
        });
        this->applyTrackedSessions(sessions);
    }

    void PlayData::writeLog(const std::string & more) {
        std::ofstream("/switch/NX-Activity-Log/app.log") << more << "\n" << this->log;
    }

    std::vector<HostRun> PlayData::hostRuns(u64 now) {
        std::vector<HostRun> runs;
        bool open = false, focused = false;
        for (PlayEvent * event : this->events) {
            const u64 time = event->clockTimestamp;
            if (event->type != PlayEvent_Applet || (!open && event->eventType != Applet_Launch)) {
                continue;
            }
            if (event->eventType == Applet_Launch) {
                runs.push_back({time, time, {}});
                open = true;
                focused = false;
                continue;
            }
            HostRun & run = runs.back();
            run.end = std::max(run.end, time);
            if (event->eventType == Applet_InFocus && !focused) {
                run.focus.push_back({time, time});
            } else if (focused) {
                run.focus.back().second = std::max(run.focus.back().first, time);
            }
            focused = (event->eventType == Applet_InFocus);
            open = (event->eventType != Applet_Exit);
        }
        // This app runs in the last one
        if (open) {
            runs.back().end = std::max(runs.back().end, now);
            if (focused) {
                runs.back().focus.back().second = runs.back().end;
            }
        }
        return runs;
    }

    void PlayData::applyTrackedSessions(const std::vector<TrackedSession> & sessions) {
        if (sessions.empty()) {
            return;
        }

        // All users, for sessions without a matching one in the system's log
        std::vector<AccountUid> allUsers(ACC_USER_LIST_SIZE);
        s32 total = 0;
        if (R_FAILED(accountListAllUsers(allUsers.data(), ACC_USER_LIST_SIZE, &total))) {
            total = 0;
        }
        allUsers.resize(total);

        for (const TrackedSession & session : sessions) {
            this->tracked.push_back({session, {}});
            for (const AccountUid & user : allUsers) {
                if (session.users.find(userKey(user)) != std::string::npos) {
                    this->tracked.back().users.push_back(user);
                }
            }
        }

        // Go over the log one launch at a time, dropping each that overlaps a tracked session
        std::vector<PlayEvent *> kept;
        size_t a = 0;
        while (a < this->events.size()) {
            size_t b = a + 1;
            while (b < this->events.size() && this->events[b]->eventType != Applet_Launch) {
                b++;
            }

            bool host = false;
            if (this->events[a]->eventType == Applet_Launch) {
                // Up to the last event of the title itself: account events may come much later
                std::vector<AccountUid> users;
                u64 start = this->events[a]->clockTimestamp;
                u64 end = start;
                for (size_t i = a; i < b; i++) {
                    if (this->events[i]->type == PlayEvent_Applet) {
                        end = std::max(end, this->events[i]->clockTimestamp);
                    } else if (std::find(users.begin(), users.end(), this->events[i]->userID) == users.end()) {
                        users.push_back(this->events[i]->userID);
                    }
                }

                for (UserSession & t : this->tracked) {
                    if (t.session.start() < end && t.session.end() > start) {
                        host = true;
                        if (t.users.empty()) {
                            t.users = users;
                        }
                    }
                }

                if (host) {
                    RecentPlayStatistics * stats = this->countPlaytime({{a, b - a}}, 0, std::numeric_limits<u64>::max());
                    for (const AccountUid & user : users) {
                        this->hosted.push_back({this->events[a]->titleID, user, stats->playtime, stats->launches});
                    }
                    delete stats;
                }
            }

            for (; a < b; a++) {
                if (host) {
                    delete this->events[a];
                } else {
                    kept.push_back(this->events[a]);
                }
            }
        }

        // Insert each session before the first launch that came after it
        this->events.clear();
        size_t next = 0;
        auto insert = [this, &allUsers](UserSession & t) {
            if (t.users.empty()) {
                t.users = allUsers;
            }
            auto add = [this, &t](PlayEventType type, EventType event, u64 time, AccountUid user) {
                this->events.push_back(new PlayEvent{type, user, t.session.titleID, event, time, time});
            };
            add(PlayEvent_Applet, Applet_Launch, t.session.start(), {});
            for (const AccountUid & user : t.users) {
                add(PlayEvent_Account, Account_Active, t.session.start(), user);
            }
            for (const std::pair<uint64_t, uint64_t> & s : t.session.stretches) {
                add(PlayEvent_Applet, Applet_InFocus, s.first, {});
                add(PlayEvent_Applet, Applet_OutFocus, s.second, {});
            }
            add(PlayEvent_Applet, Applet_Exit, t.session.end(), {});
        };
        for (PlayEvent * event : kept) {
            while (event->eventType == Applet_Launch && next < this->tracked.size() && this->tracked[next].session.start() < event->clockTimestamp) {
                insert(this->tracked[next++]);
            }
            this->events.push_back(event);
        }
        while (next < this->tracked.size()) {
            insert(this->tracked[next++]);
        }
    }

    std::vector<Title *> PlayData::getMissingTitles(std::vector<Title *> passed) {
        // Iterate over events and summaries, creating title objects for
        // titles not present in passed vector
        std::vector <Title *> missing;

        for (std::pair<u64, std::string> title : this->titles) {
            std::vector<Title *>::iterator it = std::find_if(passed.begin(), passed.end(), [title](Title * t) {
                return (title.first == t->titleID() && t->isKnown());
            });
            if (it == passed.end()) {
                missing.push_back(new Title(title.first, title.second));
            }
        }

        // Likewise for games recorded by the plugin (newest first, to use the latest name that is one)
        std::vector<TitleID> done;
        for (size_t i = this->tracked.size(); i-- > 0;) {
            const TrackedSession & session = this->tracked[i].session;
            auto sameID = [&session](Title * t) {
                return (session.titleID == t->titleID() && t->isKnown());
            };
            if (std::find(done.begin(), done.end(), session.titleID) != done.end()) {
                continue;
            }
            done.push_back(session.titleID);
            if (std::none_of(passed.begin(), passed.end(), sameID) && std::none_of(missing.begin(), missing.end(), sameID)) {
                auto better = std::find_if(this->tracked.rbegin(), this->tracked.rend(), [&session](const UserSession & t) {
                    return (t.session.titleID == session.titleID && !isCode(t.session.name) && t.session.name != t.session.key);
                });
                const TrackedSession & best = (better == this->tracked.rend() ? session : better->session);
                // (one from the loop above may be there without a name)
                auto nameless = std::find_if(missing.begin(), missing.end(), [&session](Title * t) { return session.titleID == t->titleID(); });
                if (nameless != missing.end()) {
                    delete *nameless;
                    missing.erase(nameless);
                }
                missing.push_back(new Title(session.titleID, best.name, best.cover, best.key));
            }
        }

        return missing;
    }

    Origin PlayData::originOf(TitleID titleID) {
        auto last = std::find_if(this->tracked.rbegin(), this->tracked.rend(), [titleID](const UserSession & t) { return t.session.titleID == titleID; });
        return last == this->tracked.rend() ? NX::originOf(titleID, "", "") : NX::originOf(titleID, last->session.key, last->session.cover);
    }

    std::string userKey(AccountUid user) {
        char key[33];
        std::snprintf(key, sizeof(key), "%016llx%016llx", static_cast<unsigned long long>(user.uid[0]), static_cast<unsigned long long>(user.uid[1]));
        return key;
    }

    std::vector<TrackedSession> PlayData::allSessions() {
        std::map<std::pair<u64, u64>, const TrackedSession *> known;
        for (const UserSession & t : this->tracked) {
            known[{t.session.titleID, t.session.start()}] = &t.session;
        }

        std::vector<TrackedSession> all;
        u64 started = 0, steady = 0;    // The stretch that is open
        auto finish = [&all]() {
            if (!all.empty() && all.back().stretches.empty()) {
                all.pop_back();
            }
        };
        for (const PlayEvent * event : this->events) {
            if (event->eventType == Applet_Launch) {
                finish();
                started = 0;
                char key[24];
                std::snprintf(key, sizeof(key), "own:%016llx", static_cast<unsigned long long>(event->titleID));
                auto it = known.find({event->titleID, event->clockTimestamp});
                all.push_back(it == known.end() ? TrackedSession{event->titleID, "", "", {}, key}
                                                : TrackedSession{event->titleID, it->second->name, it->second->cover, {}, it->second->key});
            } else if (all.empty()) {
                continue;
            } else if (event->type == PlayEvent_Account) {
                const std::string user = userKey(event->userID);
                std::string & users = all.back().users;
                if (users.find(user) == std::string::npos) {
                    users += (users.empty() ? "" : ",") + user;
                }
            } else if (event->eventType == Applet_InFocus) {
                started = event->clockTimestamp;
                steady = event->steadyTimestamp;
            } else if (event->eventType == Applet_OutFocus && started != 0) {
                // (the steady clock is right even if the other was changed)
                if (event->steadyTimestamp > steady) {
                    all.back().stretches.push_back({started, started + event->steadyTimestamp - steady});
                }
                started = 0;
            }
        }
        finish();
        std::stable_sort(all.begin(), all.end(), [](const TrackedSession & a, const TrackedSession & b) { return a.start() < b.start(); });
        return all;
    }

    std::vector<TitleID> PlayData::eventTitleIDs() {
        std::vector<TitleID> ids;
        for (PlayEvent * event : this->events) {
            if (event->type == PlayEvent_Applet && std::find(ids.begin(), ids.end(), event->titleID) == ids.end()) {
                ids.push_back(event->titleID);
            }
        }
        return ids;
    }

    std::vector<PlayEvent> PlayData::getPlayEvents(u64 start, u64 end, TitleID titleID, AccountUid userID) {
        std::vector<PlayEvent> events;

        // Get a vector of PD_Sessions -> should only be one if the provided timestamps are correct
        std::vector<PD_Session> sessions = this->getPDSessions(titleID, userID, start, end);
        for (size_t i = 0; i < sessions.size(); i++) {
            for (size_t j = sessions[i].index; j < sessions[i].index + sessions[i].num; j++) {
                // Ignore repeated OutFocus events
                if (this->events[j]->eventType == Applet_OutFocus && this->events[j-1]->eventType == Applet_OutFocus) {
                    continue;
                }
                events.push_back(*this->events[j]);
            }
        }

        return events;
    }

    std::vector<PlaySession> PlayData::getPlaySessionsForUser(TitleID titleID, AccountUid userID) {
        // Get list of pd_sessions
        struct tm end = Utils::Time::getTmForCurrentTime();
        std::vector<PD_Session> pd_sessions = this->getPDSessions(titleID, userID, 0, std::mktime(&end));

        // Create PlaySessions for each PD_Session
        std::vector<PlaySession> sessions;
        for (size_t i = 0; i < pd_sessions.size(); i++) {
            struct PlaySession p;
            p.startTimestamp = 0;
            p.endTimestamp = 0;

            // Get start and end timestamps
            for (size_t j = pd_sessions[i].index; j < pd_sessions[i].index + pd_sessions[i].num; j++) {
                switch (this->events[j]->eventType) {
                    // Ignore account events
                    case Account_Active:
                    case Account_Inactive:
                    case Applet_InFocus:
                        break;

                    // Set start/end timestamps
                    case Applet_Launch:
                        p.startTimestamp = this->events[j]->clockTimestamp;
                        break;

                    case Applet_Exit:
                        p.endTimestamp = this->events[j]->clockTimestamp;
                        break;


                    case Applet_OutFocus:
                        p.endTimestamp = this->events[j]->clockTimestamp;   // In case of a firmware crash there is no Applet_Exit event logged

                        // Move to last out focus (I don't know why the log has multiple)
                        while (j+1 < this->events.size()) {
                            if (this->events[j+1]->eventType == Applet_OutFocus) {
                                j++;
                            } else {
                                break;
                            }
                        }
                        break;
                }
            }

            // Get playtime
            RecentPlayStatistics * rps = countPlaytime(pd_sessions, p.startTimestamp, p.endTimestamp);
            p.playtime = rps->playtime;
            delete rps;

            sessions.push_back(p);
        }

        return sessions;
    }

    RecentPlayStatistics * PlayData::getRecentStatisticsForUser(u64 start_ts, u64 end_ts, AccountUid userID) {
        return this->countPlaytime(this->getPDSessions(0, userID, start_ts, end_ts), start_ts, end_ts);
    }

    RecentPlayStatistics * PlayData::getRecentStatisticsForTitleAndUser(TitleID titleID, u64 start_ts, u64 end_ts, AccountUid userID) {
        RecentPlayStatistics * s = this->countPlaytime(this->getPDSessions(titleID, userID, start_ts, end_ts), start_ts, end_ts);
        s->titleID = titleID;
        return s;
    }

    PlayStatistics * PlayData::getStatisticsForUser(TitleID titleID, AccountUid userID) {
        PdmPlayStatistics tmp = {};
        if (R_FAILED(pdmqryQueryPlayStatisticsByApplicationIdAndUserAccountId(titleID, userID, false, &tmp))) {
            tmp = {};
        }
        u64 first = tmp.first_timestamp_user;
        u64 last = tmp.last_timestamp_user;
        s64 playtime = tmp.playtime / 1000000000;
        s64 launches = tmp.total_launches;

        // Take away the time it was only hosting the homebrew menu
        for (const HostedTime & h : this->hosted) {
            if (h.titleID == titleID && h.userID == userID) {
                playtime -= h.playtime;
                launches -= h.launches;
            }
        }
        if (launches <= 0 || playtime < 0) {
            playtime = 0;
        }
        if (launches <= 0) {
            launches = 0;
            first = 0;
            last = 0;
        }

        // Add what the plugin recorded
        for (const UserSession & t : this->tracked) {
            if (t.session.titleID == titleID && std::find(t.users.begin(), t.users.end(), userID) != t.users.end()) {
                // The console's totals still have what its log has forgotten
                if (t.session.key.rfind("own:", 0) == 0 && tmp.first_timestamp_user != 0 && tmp.first_timestamp_user <= t.session.start() + 60) {
                    continue;
                }
                playtime += t.session.playtime();
                launches++;
                first = (first == 0 ? t.session.start() : std::min(first, t.session.start()));
                last = std::max(last, t.session.end());
            }
        }

        PlayStatistics * stats = new PlayStatistics;
        stats->titleID = titleID;
        stats->firstPlayed = (first == 0 ? 0 : Utils::Time::posixTimestampToPdm(first));
        stats->lastPlayed = (last == 0 ? 0 : Utils::Time::posixTimestampToPdm(last));
        stats->playtime = playtime;
        stats->launches = launches;
        return stats;
    }

    PlayData::~PlayData() {
        for (PlayEvent * event : this->events) {
            delete event;
        }
        for (PlayStatistics * stats : this->summaries) {
            delete stats;
        }
    }
};
