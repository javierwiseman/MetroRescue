// Models.h - shared data models and configuration for MetroRescue
// Owner: Cris (Leader/Architect). All members include this header.
#ifndef MODELS_H
#define MODELS_H

#include <string>

// ---------------------------------------------------------------
// Simulation configuration (documented baseline from the project)
// ---------------------------------------------------------------
namespace cfg {
const int NUM_TEAMS              = 8;    // rescue teams
const int NUM_AMBULANCES         = 5;
const int NUM_CENTERS            = 4;
const int CENTER_CAPACITY        = 50;   // persons per evacuation center
const int RELIEF_PACKS           = 150;  // starting relief inventory

const int MIN_SEVERITY           = 1;    // 1 = minor ... 5 = life-threatening
const int MAX_SEVERITY           = 5;
const int MAX_PRIORITY           = 5;    // escalation never goes above this
const int ESCALATION_THRESHOLD   = 30;   // minutes of waiting per +1 priority

const int NUM_LOCATIONS          = 10;
const char* const LOCATIONS[NUM_LOCATIONS] = {
    "Quezon City", "Manila", "Pasig", "Marikina", "Makati",
    "Taguig", "Mandaluyong", "Caloocan", "Pasay", "Paranaque"};

const int NUM_INCIDENT_TYPES     = 4;
const char* const INCIDENT_TYPES[NUM_INCIDENT_TYPES] = {
    "Trapped", "Injured", "Stranded", "Flooded"};
}

// ---------------------------------------------------------------
// Status model and allowed transitions (prevents invalid changes)
// ---------------------------------------------------------------
enum Status { PENDING, DISPATCHED, SUSPENDED, COMPLETED, CANCELLED };

inline const char* statusName(Status s) {
    switch (s) {
        case PENDING:    return "Pending";
        case DISPATCHED: return "Dispatched";
        case SUSPENDED:  return "Suspended";
        case COMPLETED:  return "Completed";
        case CANCELLED:  return "Cancelled";
    }
    return "Unknown";
}

// PENDING    -> DISPATCHED | CANCELLED
// DISPATCHED -> COMPLETED | SUSPENDED | CANCELLED
// SUSPENDED  -> DISPATCHED | CANCELLED
// COMPLETED / CANCELLED are final.
inline bool isValidTransition(Status from, Status to) {
    switch (from) {
        case PENDING:    return to == DISPATCHED || to == CANCELLED;
        case DISPATCHED: return to == COMPLETED || to == SUSPENDED || to == CANCELLED;
        case SUSPENDED:  return to == DISPATCHED || to == CANCELLED;
        default:         return false;
    }
}

// ---------------------------------------------------------------
// Emergency request record
// ---------------------------------------------------------------
struct EmergencyRequest {
    int         id;
    std::string location;
    std::string incidentType;
    int         severity;       // original severity (1..5)
    int         priority;       // effective priority (severity + escalation)
    int         escalations;    // how many levels it has been escalated
    int         arrivalTime;    // simulated clock (minutes)
    int         dispatchTime;   // -1 until dispatched
    int         seq;            // insertion order in the priority queue (tie-break)
    Status      status;
    int         assignedTeamId; // -1 if none

    EmergencyRequest()
        : id(0), severity(1), priority(1), escalations(0), arrivalTime(0),
          dispatchTime(-1), seq(0), status(PENDING), assignedTeamId(-1) {}
};

// ---------------------------------------------------------------
// Relief request record (Module 7)
// ---------------------------------------------------------------
struct ReliefRequest {
    int         id;
    std::string location;
    int         packs;          // relief packs requested
    int         arrivalTime;
    Status      status;         // PENDING -> COMPLETED (distributed) / CANCELLED

    ReliefRequest() : id(0), packs(0), arrivalTime(0), status(PENDING) {}
};

// ---------------------------------------------------------------
// Rescue team (Module 3)
// ---------------------------------------------------------------
enum TeamState { TEAM_AVAILABLE, TEAM_BUSY, TEAM_UNAVAILABLE };

inline const char* teamStateName(TeamState s) {
    switch (s) {
        case TEAM_AVAILABLE:   return "Available";
        case TEAM_BUSY:        return "Busy";
        case TEAM_UNAVAILABLE: return "Unavailable";
    }
    return "Unknown";
}

struct Team {
    int       id;
    TeamState state;
    Team() : id(0), state(TEAM_AVAILABLE) {}
    Team(int i, TeamState s) : id(i), state(s) {}
};

#endif
