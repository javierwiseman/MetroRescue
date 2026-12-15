// Queue.h - Manual FIFO queue (singly linked nodes, front + rear pointers)
// Used by Module 1 (Emergency Registration) and Module 7 (Relief Distribution).
// No STL container is used for the queue logic.
#ifndef QUEUE_H
#define QUEUE_H

template <typename T>
class Queue {
private:
    struct Node {
        T     data;
        Node* next;
        explicit Node(const T& d) : data(d), next(nullptr) {}
    };

    Node* front_;
    Node* rear_;
    int   size_;
    int   capacity_;   // upper limit so overflow can be demonstrated

public:
    explicit Queue(int capacity = 1000)
        : front_(nullptr), rear_(nullptr), size_(0), capacity_(capacity) {}

    ~Queue() { clear(); }

    Queue(const Queue&)            = delete;
    Queue& operator=(const Queue&) = delete;

    bool isEmpty() const { return size_ == 0; }
    bool isFull()  const { return size_ >= capacity_; }
    int  size()    const { return size_; }
    int  capacity() const { return capacity_; }

    // O(1) - add at rear. Returns false on overflow.
    bool enqueue(const T& value) {
        if (isFull()) return false;
        Node* n = new Node(value);
        if (rear_ == nullptr) front_ = rear_ = n;   // first element
        else { rear_->next = n; rear_ = n; }
        ++size_;
        return true;
    }

    // O(1) - remove from front. Returns false on underflow.
    bool dequeue(T& out) {
        if (isEmpty()) return false;
        Node* n = front_;
        out = n->data;
        front_ = n->next;
        if (front_ == nullptr) rear_ = nullptr;     // queue became empty
        delete n;
        --size_;
        return true;
    }

    // O(1) - look at front / rear without removing
    bool peekFront(T& out) const {
        if (isEmpty()) return false;
        out = front_->data;
        return true;
    }
    bool peekRear(T& out) const {
        if (isEmpty()) return false;
        out = rear_->data;
        return true;
    }

    // O(n) - visit every element from front to rear
    template <typename Func>
    void forEach(Func f) const {
        for (Node* cur = front_; cur != nullptr; cur = cur->next) f(cur->data);
    }

    void clear() {
        T tmp;
        while (dequeue(tmp)) {}
    }
};

#endif
