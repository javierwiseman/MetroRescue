// main.cpp - MetroRescue console integration (Cris)
// Integrates: M1 Registration Queue, M2 Critical Priority Queue,
//             M3 Team Rotation Circular Queue, M7 Relief Queue.
// Hooks for M4 (Deque), M5 (Dispatch Recovery Stack), M6 (Undo/Redo) and
// M8 (Suspended Rescue Stack) are marked with "HOOK" comments for teammates.
//
// Build:  g++ -std=c++17 -Wall -Wextra -I include src/main.cpp -o metrorescue
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include "Models.h"
#include "Queue.h"
#include "PriorityQueue.h"
#include "CircularQueue.h"

using namespace std;

// ---------------------------------------------------------------
// System state
// ---------------------------------------------------------------
struct System {
    Queue<EmergencyRequest> registration;   // Module 1 (FIFO)
    PriorityQueue           critical;       // Module 2
    CircularQueue           teams;          // Module 3
    Queue<ReliefRequest>    relief;         // Module 7 (FIFO)

    vector<EmergencyRequest> records;       // audit: every request ever registered
    vector<ReliefRequest>    reliefRecords;
    vector<string>           audit;         // audit trail

    int clock;
    int reliefStock;
    int reliefDistributed;

    System() : registration(1000), critical(1000), teams(cfg::NUM_TEAMS),
               relief(1000), clock(0), reliefStock(cfg::RELIEF_PACKS),
               reliefDistributed(0) {
        for (int i = 1; i <= cfg::NUM_TEAMS; ++i)
            teams.enqueue(Team(i, TEAM_AVAILABLE));
    }
};

// ---------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------
static void log(System& s, const string& msg) {
    ostringstream o;
    o << "t=" << s.clock << " | " << msg;
    s.audit.push_back(o.str());
}

static EmergencyRequest* findRecord(System& s, int id) {
    for (size_t i = 0; i < s.records.size(); ++i)
        if (s.records[i].id == id) return &s.records[i];
    return nullptr;
}

static bool setStatus(System& s, EmergencyRequest& r, Status to) {
    if (!isValidTransition(r.status, to)) {
        cout << "  ! Invalid transition " << statusName(r.status) << " -> "
             << statusName(to) << " for request " << r.id << "\n";
        return false;
    }
    ostringstream o;
    o << "Request " << r.id << ": " << statusName(r.status) << " -> " << statusName(to);
    r.status = to;
    log(s, o.str());
    return true;
}

static string toLower(string x) {
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = (char)tolower((unsigned char)x[i]);
    return x;
}

// Accepts a plain city name OR a full address that contains a city name,
// case-insensitive (e.g. "2318 Arellano Brgy 777 Sta Ana Manila" -> "Manila").
// If several cities appear, the one that appears LAST wins (addresses end
// with the city). On success `loc` is replaced by the canonical city name.
static bool validLocation(string& loc) {
    string in = toLower(loc);
    int best = -1;
    size_t bestPos = 0;
    for (int i = 0; i < cfg::NUM_LOCATIONS; ++i) {
        string city = toLower(cfg::LOCATIONS[i]);
        size_t pos = in.rfind(city);
        if (pos == string::npos) continue;
        if (best == -1 || pos > bestPos) { best = i; bestPos = pos; }
    }
    // also accept the accented spelling "Parañaque" (UTF-8 n-tilde)
    if (best == -1 && in.find("para\xC3\xB1" "aque") != string::npos)
        best = 9;   // index of "Paranaque" in cfg::LOCATIONS
    if (best == -1) return false;
    loc = cfg::LOCATIONS[best];
    return true;
}

// Case-insensitive match; on success `t` becomes the canonical type name.
static bool validType(string& t) {
    string in = toLower(t);
    for (int i = 0; i < cfg::NUM_INCIDENT_TYPES; ++i)
        if (in == toLower(cfg::INCIDENT_TYPES[i])) { t = cfg::INCIDENT_TYPES[i]; return true; }
    return false;
}

// ---------------------------------------------------------------
// MODULE 1 - Emergency registration (validate + FIFO enqueue)
// ---------------------------------------------------------------
static bool registerRequest(System& s, EmergencyRequest r, bool quiet = false) {
    string err;
    if (r.id <= 0)                                              err = "ID must be positive";
    else if (findRecord(s, r.id) != nullptr)                    err = "duplicate request ID";
    else if (!validLocation(r.location))                        err = "unknown location";
    else if (!validType(r.incidentType))                        err = "unknown incident type (use: Trapped, Injured, Stranded, Flooded)";
    else if (r.severity < cfg::MIN_SEVERITY || r.severity > cfg::MAX_SEVERITY)
                                                                err = "severity must be 1-5";
    else if (r.arrivalTime < 0)                                 err = "invalid arrival time";

    if (!err.empty()) {
        if (!quiet) cout << "  ! Rejected: " << err << "\n";
        return false;
    }
    r.priority = r.severity;
    r.status = PENDING;
    if (!s.registration.enqueue(r)) {
        if (!quiet) cout << "  ! Registration queue is full (overflow)\n";
        return false;
    }
    s.records.push_back(r);
    ostringstream o;
    o << "Registered request " << r.id << " (" << r.location << ", " << r.incidentType
      << ", severity " << r.severity << ")";
    log(s, o.str());
    if (!quiet) cout << "  Registered request " << r.id << ".\n";
    return true;
}

// Move validated requests from the FIFO registration queue to the priority queue.
static int forwardToPriorityQueue(System& s) {
    int moved = 0;
    EmergencyRequest r;
    while (s.registration.dequeue(r)) {
        if (!s.critical.insert(r)) {
            cout << "  ! Could not insert request " << r.id << " into priority queue\n";
            continue;
        }
        ++moved;
    }
    log(s, "Forwarded " + to_string(moved) + " request(s) to the priority queue");
    return moved;
}

// Reproducible dataset: fixed-seed linear congruential generator.
static int loadBatch(System& s, int count, int startId) {
    unsigned long long seed = 2026ULL;
    auto rnd = [&seed](int mod) {
        seed = (seed * 6364136223846793005ULL + 1442695040888963407ULL);
        return (int)((seed >> 33) % (unsigned long long)mod);
    };
    int t = s.clock, ok = 0;
    for (int i = 0; i < count; ++i) {
        EmergencyRequest r;
        r.id = startId + i;
        r.location = cfg::LOCATIONS[rnd(cfg::NUM_LOCATIONS)];
        r.incidentType = cfg::INCIDENT_TYPES[rnd(cfg::NUM_INCIDENT_TYPES)];
        r.severity = 1 + rnd(cfg::MAX_SEVERITY);
        t += rnd(4);                       // arrivals every 0-3 minutes
        r.arrivalTime = t;
        if (registerRequest(s, r, true)) ++ok;
    }
    if (t > s.clock) s.clock = t;
    return ok;
}

// ---------------------------------------------------------------
// MODULE 2 + 3 - Dispatch the most critical request to the next team
// ---------------------------------------------------------------
static void dispatchNext(System& s) {
    if (s.critical.isEmpty()) { cout << "  No critical requests waiting.\n"; return; }
    if (s.teams.countState(TEAM_AVAILABLE) == 0) {
        cout << "  No eligible team available. Request stays in the priority queue.\n";
        return;   // HOOK (M4/M8): suspend or reassign when nothing is available
    }
    EmergencyRequest r;
    Team t;
    s.critical.extractMax(r);
    s.teams.assignNextAvailable(t);

    EmergencyRequest* rec = findRecord(s, r.id);
    if (rec == nullptr) { cout << "  ! Record missing for " << r.id << "\n"; return; }
    if (!setStatus(s, *rec, DISPATCHED)) return;
    rec->assignedTeamId = t.id;
    rec->dispatchTime = s.clock;
    rec->priority = r.priority;
    rec->escalations = r.escalations;

    cout << "  Dispatched request " << r.id << " (priority " << r.priority
         << ", " << r.location << ") -> Team " << t.id << "\n";
    ostringstream o;
    o << "Dispatch: request " << r.id << " -> team " << t.id;
    log(s, o.str());
}

static void completeRequest(System& s, int id) {
    EmergencyRequest* rec = findRecord(s, id);
    if (rec == nullptr) { cout << "  Request not found.\n"; return; }
    if (rec->status != DISPATCHED) {
        cout << "  Only dispatched requests can be completed (status: "
             << statusName(rec->status) << ").\n";
        return;
    }
    if (!setStatus(s, *rec, COMPLETED)) return;
    s.teams.setState(rec->assignedTeamId, TEAM_AVAILABLE);   // release resource
    cout << "  Request " << id << " completed. Team " << rec->assignedTeamId << " released.\n";
}

// ---------------------------------------------------------------
// MODULE 7 - Relief distribution (FIFO, no negative inventory)
// ---------------------------------------------------------------
static void registerRelief(System& s, const string& locInput, int packs) {
    string loc = locInput;
    if (!validLocation(loc)) { cout << "  ! Unknown location\n"; return; }
    if (packs <= 0)          { cout << "  ! Packs must be positive\n"; return; }
    ReliefRequest r;
    r.id = (int)s.reliefRecords.size() + 1;
    r.location = loc;
    r.packs = packs;
    r.arrivalTime = s.clock;
    if (!s.relief.enqueue(r)) { cout << "  ! Relief queue is full\n"; return; }
    s.reliefRecords.push_back(r);
    cout << "  Relief request R" << r.id << " queued (" << packs << " packs, " << loc << ").\n";
    log(s, "Relief request R" + to_string(r.id) + " queued");
}

static void processRelief(System& s) {
    ReliefRequest r;
    if (!s.relief.peekFront(r)) { cout << "  Relief queue is empty.\n"; return; }
    if (r.packs > s.reliefStock) {
        cout << "  Insufficient stock for R" << r.id << " (needs " << r.packs
             << ", have " << s.reliefStock << "). Request stays at the front of the queue.\n";
        return;
    }
    s.relief.dequeue(r);
    s.reliefStock -= r.packs;
    s.reliefDistributed += r.packs;
    s.reliefRecords[r.id - 1].status = COMPLETED;
    cout << "  Distributed " << r.packs << " packs to " << r.location
         << " (R" << r.id << "). Stock left: " << s.reliefStock << "\n";
    log(s, "Relief R" + to_string(r.id) + " distributed");
}

// ---------------------------------------------------------------
// Display and reports
// ---------------------------------------------------------------
static void showStructures(System& s) {
    cout << "\n=== DATA STRUCTURE TRACE (clock t=" << s.clock << ") ===\n";
    cout << "  [Registration Queue - FIFO] size=" << s.registration.size() << "\n";
    EmergencyRequest f, rr;
    if (s.registration.peekFront(f) && s.registration.peekRear(rr))
        cout << "    FRONT -> ID " << f.id << " (t=" << f.arrivalTime << ")   REAR -> ID "
             << rr.id << " (t=" << rr.arrivalTime << ")\n";
    else cout << "    (empty)\n";
    s.critical.display(cout);
    s.teams.display(cout);
    cout << "  [Relief Queue - FIFO] size=" << s.relief.size() << " | stock=" << s.reliefStock << "\n";
    ReliefRequest a, b;
    if (s.relief.peekFront(a) && s.relief.peekRear(b))
        cout << "    FRONT -> R" << a.id << " (" << a.packs << " packs)   REAR -> R"
             << b.id << " (" << b.packs << " packs)\n";
}

static void showReport(System& s) {
    int cnt[5] = {0, 0, 0, 0, 0};
    long waitSum = 0; int waitN = 0;
    for (size_t i = 0; i < s.records.size(); ++i) {
        cnt[s.records[i].status]++;
        if (s.records[i].dispatchTime >= 0) {
            waitSum += s.records[i].dispatchTime - s.records[i].arrivalTime;
            ++waitN;
        }
    }
    int total = (int)s.records.size();
    int unresolved = cnt[PENDING] + cnt[DISPATCHED] + cnt[SUSPENDED];
    cout << "\n=== REPORT (clock t=" << s.clock << " min) ===\n";
    cout << "  Total registered      : " << total << "\n";
    cout << "  Pending / Dispatched / Suspended / Completed / Cancelled: "
         << cnt[PENDING] << " / " << cnt[DISPATCHED] << " / " << cnt[SUSPENDED]
         << " / " << cnt[COMPLETED] << " / " << cnt[CANCELLED] << "\n";
    cout << fixed << setprecision(2);
    cout << "  Avg waiting time (min): ";
    if (waitN) cout << (double)waitSum / waitN << "  [dispatchTime - arrivalTime]\n";
    else cout << "n/a\n";
    cout << "  Completion rate (%)   : "
         << (total ? 100.0 * cnt[COMPLETED] / total : 0.0) << "  [completed / total]\n";
    cout << "  Unresolved incidents  : " << unresolved << "\n";
    int busy = s.teams.countState(TEAM_BUSY);
    cout << "  Team utilization (%)  : " << 100.0 * busy / s.teams.size()
         << "  [busy teams / total teams, now]\n";
    cout << "  Relief distributed    : " << s.reliefDistributed << " of "
         << cfg::RELIEF_PACKS << " packs (" << 100.0 * s.reliefDistributed / cfg::RELIEF_PACKS
         << "%), stock left " << s.reliefStock << "\n";
    cout << "  Relief requests waiting: " << s.relief.size() << "\n";
}

// ---------------------------------------------------------------
// Input helpers (EOF-safe)
// ---------------------------------------------------------------
static bool readLine(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out)) return false;
    return true;
}
static bool readInt(const string& prompt, int& out) {
    string line;
    if (!readLine(prompt, line)) return false;
    try { out = stoi(line); }
    catch (...) { out = -1; }
    return true;
}

static void printMenu() {
    cout << "\n========== MetroRescue ==========\n"
         << " 1  Register emergency (manual)       [M1]\n"
         << " 2  Load batch simulation (200)       [M1]\n"
         << " 3  Forward registered -> priority Q  [M1->M2]\n"
         << " 4  Advance clock + escalate          [M2]\n"
         << " 5  Dispatch next critical request    [M2+M3]\n"
         << " 6  Complete a dispatched request     [M3]\n"
         << " 7  Set team unavailable / available  [M3]\n"
         << " 8  Register relief request           [M7]\n"
         << " 9  Process next relief request       [M7]\n"
         << "10  Show data structures (front/rear/priority)\n"
         << "11  Report\n"
         << "12  Audit log (last 15)\n"
         << " 0  Exit\n";
}

int main() {
    System sys;
    cout << "MetroRescue - academic simulation (all data is fictional)\n";
    cout << "Locations: ";
    for (int i = 0; i < cfg::NUM_LOCATIONS; ++i)
        cout << cfg::LOCATIONS[i] << (i + 1 < cfg::NUM_LOCATIONS ? ", " : "\n");
    cout << "Types: Trapped, Injured, Stranded, Flooded | Severity 1-5\n";

    int choice = -1;
    while (true) {
        printMenu();
        if (!readInt("Choice: ", choice)) break;
        if (choice == 0) break;

        if (choice == 1) {
            EmergencyRequest r;
            string tmp;
            if (!readInt("  Request ID: ", r.id)) break;
            if (!readLine("  Location: ", r.location)) break;
            if (!readLine("  Incident type: ", r.incidentType)) break;
            if (!readInt("  Severity (1-5): ", r.severity)) break;
            r.arrivalTime = sys.clock;
            registerRequest(sys, r);
        } else if (choice == 2) {
            int startId = (int)sys.records.size() + 1;
            int ok = loadBatch(sys, 200, startId);
            cout << "  Loaded " << ok << " of 200 requests. Clock is now t=" << sys.clock << ".\n";
        } else if (choice == 3) {
            cout << "  Forwarded " << forwardToPriorityQueue(sys) << " request(s).\n";
        } else if (choice == 4) {
            int mins;
            if (!readInt("  Advance clock by (minutes): ", mins)) break;
            if (mins < 0) { cout << "  ! Invalid minutes\n"; continue; }
            sys.clock += mins;
            int n = sys.critical.escalate(sys.clock, cfg::ESCALATION_THRESHOLD);
            cout << "  Clock t=" << sys.clock << ". Escalated " << n << " request(s) (threshold "
                 << cfg::ESCALATION_THRESHOLD << " min per +1 priority).\n";
            log(sys, "Escalation run: " + to_string(n) + " updated");
        } else if (choice == 5) {
            dispatchNext(sys);
        } else if (choice == 6) {
            int id;
            if (!readInt("  Request ID to complete: ", id)) break;
            completeRequest(sys, id);
        } else if (choice == 7) {
            int tid, mode;
            if (!readInt("  Team ID (1-8): ", tid)) break;
            if (!readInt("  1 = mark unavailable, 2 = restore: ", mode)) break;
            TeamState cur;
            if (!sys.teams.getState(tid, cur)) { cout << "  Team not found.\n"; continue; }
            if (mode == 1 && cur == TEAM_AVAILABLE) { sys.teams.setState(tid, TEAM_UNAVAILABLE); cout << "  Team " << tid << " unavailable.\n"; }
            else if (mode == 1 && cur == TEAM_BUSY) cout << "  Team is busy on an assignment. HOOK: M5/M8 suspend or reassign first.\n";
            else if (mode == 2 && cur == TEAM_UNAVAILABLE) { sys.teams.setState(tid, TEAM_AVAILABLE); cout << "  Team " << tid << " restored.\n"; }
            else cout << "  No change (team is " << teamStateName(cur) << ").\n";
        } else if (choice == 8) {
            string loc; int packs;
            if (!readLine("  Location: ", loc)) break;
            if (!readInt("  Packs requested: ", packs)) break;
            registerRelief(sys, loc, packs);
        } else if (choice == 9) {
            processRelief(sys);
        } else if (choice == 10) {
            showStructures(sys);
        } else if (choice == 11) {
            showReport(sys);
        } else if (choice == 12) {
            size_t start = sys.audit.size() > 15 ? sys.audit.size() - 15 : 0;
            for (size_t i = start; i < sys.audit.size(); ++i) cout << "  " << sys.audit[i] << "\n";
        } else {
            cout << "  Invalid choice.\n";
        }
    }
    cout << "Goodbye.\n";
    return 0;
}
