// CircularQueue.h - Module 3: Team Rotation Circular Queue
// Owner: Eugee
//
// Implementation: fixed-size array with front/rear indices and a count.
// Wraparound uses modulo: next = (index + 1) % capacity.
// No STL container is used.
//
// Fair rotation: assignNextAvailable() takes the team at the front. If it is
// eligible (available) it is marked busy and moved to the REAR so every team
// gets a turn before any team is used again. Ineligible teams (busy or
// unavailable) are skipped by rotating them to the rear as well.
#ifndef CIRCULARQUEUE_H
#define CIRCULARQUEUE_H

#include <iostream>
#include "Models.h"

class CircularQueue {
private:
    Team* arr_;
    int   cap_;
    int   front_;
    int   rear_;
    int   count_;

    int next(int i) const { return (i + 1) % cap_; }   // wraparound

public:
    explicit CircularQueue(int capacity = cfg::NUM_TEAMS)
        : arr_(new Team[capacity]), cap_(capacity),
          front_(0), rear_(capacity - 1), count_(0) {}

    ~CircularQueue() { delete[] arr_; }

    CircularQueue(const CircularQueue&)            = delete;
    CircularQueue& operator=(const CircularQueue&) = delete;

    bool isEmpty() const { return count_ == 0; }
    bool isFull()  const { return count_ == cap_; }
    int  size()    const { return count_; }
    int  capacity() const { return cap_; }

    // O(1). false on overflow.
    bool enqueue(const Team& t) {
        if (isFull()) return false;
        rear_ = next(rear_);
        arr_[rear_] = t;
        ++count_;
        return true;
    }

    // O(1). false on underflow.
    bool dequeue(Team& out) {
        if (isEmpty()) return false;
        out = arr_[front_];
        front_ = next(front_);
        --count_;
        return true;
    }

    bool peekFront(Team& out) const {
        if (isEmpty()) return false;
        out = arr_[front_];
        return true;
    }

    // O(n) worst case (scans each team at most once).
    // Gives the next eligible team in rotation order and marks it busy.
    // Returns false if no team is available.
    bool assignNextAvailable(Team& out) {
        int tries = count_;
        for (int i = 0; i < tries; ++i) {
            Team t;
            dequeue(t);
            bool eligible = (t.state == TEAM_AVAILABLE);
            if (eligible) t.state = TEAM_BUSY;
            enqueue(t);                 // rotate to rear (room is guaranteed)
            if (eligible) { out = t; return true; }
        }
        return false;
    }

    // O(n) helpers that change the state of a team already in the queue.
    bool setState(int teamId, TeamState s) {
        for (int i = 0, idx = front_; i < count_; ++i, idx = next(idx))
            if (arr_[idx].id == teamId) { arr_[idx].state = s; return true; }
        return false;
    }

    bool getState(int teamId, TeamState& s) const {
        for (int i = 0, idx = front_; i < count_; ++i, idx = next(idx))
            if (arr_[idx].id == teamId) { s = arr_[idx].state; return true; }
        return false;
    }

    int countState(TeamState s) const {
        int c = 0;
        for (int i = 0, idx = front_; i < count_; ++i, idx = next(idx))
            if (arr_[idx].state == s) ++c;
        return c;
    }

    // Trace view for the demo: front, rear, indices and wraparound.
    void display(std::ostream& os) const {
        os << "  [Circular Queue] size=" << count_ << "/" << cap_
           << " | front index=" << front_ << " | rear index=" << rear_ << "\n";
        if (isEmpty()) { os << "    (empty)\n"; return; }
        os << "    order (front -> rear):";
        for (int i = 0, idx = front_; i < count_; ++i, idx = next(idx))
            os << "  [" << idx << "]Team" << arr_[idx].id << "("
               << teamStateName(arr_[idx].state) << ")";
        os << "\n";
    }
};

#endif
