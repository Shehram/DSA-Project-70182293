#pragma once
#include "../libraries/json.hpp"
using namespace std;
using Json = nlohmann::json;
using JsonList = vector<Json>;

// Har report ka aik node hai. next pooray list ke liye hai.
class Node
{
  public:
    Json item;
    Node *next;
    Node *chain;
    Node(const Json &report)
    {
        item = report;
        next = NULL;
        chain = NULL;
    }
};
class Reports
{
  public:
    Node *head;
    Node *buckets[101];
    Reports()
    {
        head = NULL;
        for (int i = 0; i < 101; i++)
            buckets[i] = NULL;
    }
    Reports(const Reports &) = delete;
    Reports &operator=(const Reports &) = delete;
    ~Reports()
    {
        while (head != NULL)
        {
            Node *old = head;
            head = head->next;
            delete old;
        }
    }
    // Aik hi node ko linked list aur hash table dono se joro.
    void insert(const Json &item)
    {
        int id = item["id"];
        int key = id % 101;
        Node *current = new Node(item);
        current->next = head;
        head = current;
        current->chain = buckets[key];
        buckets[key] = current;
    }
    // Same remainder wali IDs aik chain mein hoti hain.
    Json *find(int id)
    {
        if (id <= 0)
            return NULL;
        Node *current = buckets[id % 101];
        while (current != NULL)
        {
            if (current->item["id"] == id)
                return &current->item;
            current = current->chain;
        }
        return NULL;
    }
    void erase(int id)
    {
        if (id <= 0)
            return;
        int key = id % 101;
        Node *current = buckets[key];
        Node *previous = NULL;
        while (current != NULL && current->item["id"] != id)
        {
            previous = current;
            current = current->chain;
        }
        if (current == NULL)
            return;
        // Pehle hash chain se nikalo.
        if (previous == NULL)
            buckets[key] = current->chain;
        else
            previous->chain = current->chain;
        // Phir linked list se nikalo aur memory free karo.
        if (head == current)
            head = current->next;
        else
        {
            previous = head;
            while (previous->next != current)
                previous = previous->next;
            previous->next = current->next;
        }
        delete current;
    }
    Json rows()
    {
        Json list = Json::array();
        Node *current = head;
        while (current != NULL)
        {
            list.push_back(current->item);
            current = current->next;
        }
        return list;
    }
};
// Separate FIFO for the report being reviewed.
class ClaimQueue
{
  public:
    struct Entry
    {
        int id;
        Entry *next;
    };
    Entry *first = nullptr, *last = nullptr;
    void enqueue(int id)
    {
        Entry *e = new Entry{id, nullptr};
        if (last)
            last->next = e;
        else
            first = e;
        last = e;
    }
    int dequeue()
    {
        if (!first)
            return 0;
        int id = first->id;
        Entry *old = first;
        first = first->next;
        if (!first)
            last = nullptr;
        delete old;
        return id;
    }
    ~ClaimQueue()
    {
        while (first)
            dequeue();
    }
};

// Rebuilt from the finder's eligible history, oldest first.
class ReturnStack
{
  public:
    struct Entry
    {
        int id;
        Entry *previous;
    };
    Entry *top = nullptr;
    void push(int id)
    {
        top = new Entry{id, top};
    }
    ~ReturnStack()
    {
        while (top)
            pop();
    }
    int pop()
    {
        if (!top)
            return 0;
        Entry *old = top;
        int id = old->id;
        top = old->previous;
        delete old;
        return id;
    }
};

class MaxHeap
{
  public:
    JsonList a;
    // Highest score first. Equal scores use the newer report.
    bool higher(int i, int j)
    {
        if (a[i]["score"] == a[j]["score"])
            return a[i]["id"] > a[j]["id"];
        return a[i]["score"] > a[j]["score"];
    }
    void insert(Json item)
    {
        a.push_back(item);
        int i = int(a.size()) - 1;
        while (i > 0 && higher(i, (i - 1) / 2))
        {
            swap(a[i], a[(i - 1) / 2]);
            i = (i - 1) / 2;
        }
    }
    Json extract()
    {
        Json best = a.front();
        a.front() = a.back();
        a.pop_back();
        int i = 0;
        while (2 * i + 1 < int(a.size()))
        {
            int child = 2 * i + 1;
            if (child + 1 < int(a.size()) && higher(child + 1, child))
                ++child;
            if (!higher(child, i))
                break;
            swap(a[i], a[child]);
            i = child;
        }
        return best;
    }
};
// Har step mein ek report ko sorted part mein sahi jagah rakho.
inline void insertionSort(JsonList &a, bool newest)
{
    for (int i = 1; i < int(a.size()); i++)
    {
        Json key = a[i];
        int j = i;
        // IDs increase with publication time.
        while (j > 0 && (newest ? a[j - 1]["id"] < key["id"] : a[j - 1]["id"] > key["id"]))
        {
            a[j] = a[j - 1];
            --j;
        }
        a[j] = key;
    }
}
