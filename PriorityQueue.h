// PriorityQueue.h - Module 2: Critical Rescue Priority Queue & Escalation
// Owner: Eugee
//
// Implementation: array-based binary MAX-HEAP (manual, no std::priority_queue).
// Ordering rule:
//   1. Higher priority is served first.
//   2. If priorities are equal -> earlier arrival first (FIFO).
//      Tie-break uses (arrivalTime, seq); seq is a running counter assigned on
//      insertion, so even identical arrival times keep insertion order.
//
// Escalation rule (documented threshold):
//   For every cfg::ESCALATION_THRESHOLD minutes a request has waited since
//   arrival, its priority rises by 1: priority = min(MAX_PRIORITY, severity + waited/threshold).
//   Escalation updates the existing record in place (no duplicates) and the
//   heap is rebuilt so ordering stays valid.
#ifndef PRIORITYQUEUE_H
#define PRIORITYQUEUE_H

#include <iostream>
#include <iomanip>
#include "Models.h"

class PriorityQueue {
private:
    EmergencyRequest* heap_;
    int size_;
    int capacity_;
    int nextSeq_;

    // true if a should be served before b
    static bool before(const EmergencyRequest& a, const EmergencyRequest& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        if (a.arrivalTime != b.arrivalTime) return a.arrivalTime < b.arrivalTime;
        return a.seq < b.seq;
    }

    void swapAt(int i, int j) {
        EmergencyRequest t = heap_[i];
        heap_[i] = heap_[j];
        heap_[j] = t;
    }

    void siftUp(int i) {                       // O(log n)
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (before(heap_[i], heap_[parent])) { swapAt(i, parent); i = parent; }
            else break;
        }
    }

    void siftDown(int i) {                     // O(log n)
        while (true) {
            int l = 2 * i + 1, r = 2 * i + 2, best = i;
            if (l < size_ && before(heap_[l], heap_[best])) best = l;
            if (r < size_ && before(heap_[r], heap_[best])) best = r;
            if (best == i) break;
            swapAt(i, best);
            i = best;
        }
    }

public:
    explicit PriorityQueue(int capacity = 1000)
        : heap_(new EmergencyRequest[capacity]), size_(0),
          capacity_(capacity), nextSeq_(0) {}

    ~PriorityQueue() { delete[] heap_; }

    PriorityQueue(const PriorityQueue&)            = delete;
    PriorityQueue& operator=(const PriorityQueue&) = delete;

    bool isEmpty() const { return size_ == 0; }
    bool isFull()  const { return size_ >= capacity_; }
    int  size()    const { return size_; }

    // O(n) - guards against duplicate requests
    bool contains(int id) const {
        for (int i = 0; i < size_; ++i)
            if (heap_[i].id == id) return true;
        return false;
    }

    // O(log n). Returns false on overflow or duplicate id.
    bool insert(EmergencyRequest r) {
        if (isFull() || contains(r.id)) return false;
        r.priority = r.severity + r.escalations;
        if (r.priority > cfg::MAX_PRIORITY) r.priority = cfg::MAX_PRIORITY;
        r.seq = nextSeq_++;
        heap_[size_] = r;
        siftUp(size_);
        ++size_;
        return true;
    }

    // O(1) - highest-priority request, not removed
    bool peek(EmergencyRequest& out) const {
        if (isEmpty()) return false;
        out = heap_[0];
        return true;
    }

    // O(log n) - remove and return the most critical request. false on underflow.
    bool extractMax(EmergencyRequest& out) {
        if (isEmpty()) return false;
        out = heap_[0];
        --size_;
        if (size_ > 0) {
            heap_[0] = heap_[size_];
            siftDown(0);
        }
        return true;
    }

    // O(n) - apply the escalation rule to every waiting request, then rebuild
    // the heap (bottom-up heapify). Returns how many requests were escalated.
    int escalate(int now, int threshold) {
        if (threshold <= 0) return 0;
        int changed = 0;
        for (int i = 0; i < size_; ++i) {
            int waited = now - heap_[i].arrivalTime;
            if (waited < threshold) continue;
            int level = waited / threshold;
            int newPriority = heap_[i].severity + level;
            if (newPriority > cfg::MAX_PRIORITY) newPriority = cfg::MAX_PRIORITY;
            if (newPriority > heap_[i].priority) {
                heap_[i].priority = newPriority;
                heap_[i].escalations = newPriority - heap_[i].severity;
                ++changed;
            }
        }
        if (changed > 0)
            for (int i = size_ / 2 - 1; i >= 0; --i) siftDown(i);
        return changed;
    }

    // Trace view for the demo: shows the top (front) and the heap array.
    void display(std::ostream& os, int maxRows = 10) const {
        os << "  [Priority Queue] size=" << size_ << "/" << capacity_ << "\n";
        if (isEmpty()) { os << "    (empty)\n"; return; }
        os << "    TOP -> ID " << heap_[0].id << " | priority " << heap_[0].priority
           << " (severity " << heap_[0].severity << ") | arrival t=" << heap_[0].arrivalTime
           << " | " << heap_[0].location << "\n";
        os << "    heap array (index: id/priority):";
        int rows = size_ < maxRows ? size_ : maxRows;
        for (int i = 0; i < rows; ++i)
            os << "  [" << i << "]:" << heap_[i].id << "/P" << heap_[i].priority;
        if (size_ > rows) os << "  ... +" << (size_ - rows) << " more";
        os << "\n";
    }
};

#endif
