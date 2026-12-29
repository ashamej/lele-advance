#pragma once

#include <QVector>
#include <cstddef>
#include <utility>

template <typename T>
class DoublyLinkedList {
public:
    struct Node {
        T value;
        Node *prev = nullptr;
        Node *next = nullptr;

        explicit Node(const T &v) : value(v) {}
        explicit Node(T &&v) : value(std::move(v)) {}
    };

    DoublyLinkedList() = default;

    ~DoublyLinkedList()
    {
        clear();
    }

    DoublyLinkedList(const DoublyLinkedList &other)
    {
        for (Node *cur = other.m_head; cur != nullptr; cur = cur->next) {
            pushBack(cur->value);
        }
    }

    DoublyLinkedList &operator=(const DoublyLinkedList &other)
    {
        if (this != &other) {
            clear();
            for (Node *cur = other.m_head; cur != nullptr; cur = cur->next) {
                pushBack(cur->value);
            }
        }
        return *this;
    }

    DoublyLinkedList(DoublyLinkedList &&other) noexcept
        : m_head(other.m_head), m_tail(other.m_tail), m_size(other.m_size)
    {
        other.m_head = nullptr;
        other.m_tail = nullptr;
        other.m_size = 0;
    }

    DoublyLinkedList &operator=(DoublyLinkedList &&other) noexcept
    {
        if (this != &other) {
            clear();
            m_head = other.m_head;
            m_tail = other.m_tail;
            m_size = other.m_size;
            other.m_head = nullptr;
            other.m_tail = nullptr;
            other.m_size = 0;
        }
        return *this;
    }

    Node *head() const { return m_head; }
    Node *tail() const { return m_tail; }
    int size() const { return m_size; }
    bool isEmpty() const { return m_size == 0; }

    Node *pushBack(const T &value)
    {
        Node *node = new Node(value);
        node->prev = m_tail;
        if (m_tail) {
            m_tail->next = node;
        } else {
            m_head = node;
        }
        m_tail = node;
        ++m_size;
        return node;
    }

    Node *pushFront(const T &value)
    {
        Node *node = new Node(value);
        node->next = m_head;
        if (m_head) {
            m_head->prev = node;
        } else {
            m_tail = node;
        }
        m_head = node;
        ++m_size;
        return node;
    }

    Node *insertAfter(Node *anchor, const T &value)
    {
        if (!anchor) {
            return pushFront(value);
        }
        if (anchor == m_tail) {
            return pushBack(value);
        }
        Node *node = new Node(value);
        node->prev = anchor;
        node->next = anchor->next;
        anchor->next->prev = node;
        anchor->next = node;
        ++m_size;
        return node;
    }

    Node *insertBefore(Node *anchor, const T &value)
    {
        if (!anchor || anchor == m_head) {
            return pushFront(value);
        }
        Node *node = new Node(value);
        node->next = anchor;
        node->prev = anchor->prev;
        anchor->prev->next = node;
        anchor->prev = node;
        ++m_size;
        return node;
    }

    void detachNode(Node *node)
    {
        if (!node) {
            return;
        }
        if (node->prev) {
            node->prev->next = node->next;
        } else {
            m_head = node->next;
        }
        if (node->next) {
            node->next->prev = node->prev;
        } else {
            m_tail = node->prev;
        }
        node->prev = nullptr;
        node->next = nullptr;
        --m_size;
    }

    bool removeNode(Node *node)
    {
        if (!node) {
            return false;
        }
        detachNode(node);
        delete node;
        return true;
    }

    bool moveNodeBefore(Node *node, Node *target)
    {
        if (!node || !target || node == target || node->next == target) {
            return false;
        }
        detachNode(node);
        node->next = target;
        node->prev = target->prev;
        if (target->prev) {
            target->prev->next = node;
        } else {
            m_head = node;
        }
        target->prev = node;
        ++m_size;
        return true;
    }

    bool moveNodeAfter(Node *node, Node *target)
    {
        if (!node || !target || node == target || target->next == node) {
            return false;
        }
        detachNode(node);
        node->prev = target;
        node->next = target->next;
        if (target->next) {
            target->next->prev = node;
        } else {
            m_tail = node;
        }
        target->next = node;
        ++m_size;
        return true;
    }

    bool moveIndex(int fromIndex, int toIndex)
    {
        if (fromIndex < 0 || toIndex < 0 || fromIndex >= m_size || toIndex >= m_size
            || fromIndex == toIndex) {
            return false;
        }
        Node *node = nodeAt(fromIndex);
        Node *target = nodeAt(toIndex);
        if (!node || !target) {
            return false;
        }
        if (fromIndex < toIndex) {
            return moveNodeAfter(node, target);
        }
        return moveNodeBefore(node, target);
    }

    Node *nodeAt(int index) const
    {
        if (index < 0 || index >= m_size) {
            return nullptr;
        }
        if (index <= m_size / 2) {
            Node *cur = m_head;
            for (int i = 0; i < index && cur; ++i) {
                cur = cur->next;
            }
            return cur;
        }
        Node *cur = m_tail;
        for (int i = m_size - 1; i > index && cur; --i) {
            cur = cur->prev;
        }
        return cur;
    }

    int indexOf(const Node *node) const
    {
        if (!node) {
            return -1;
        }
        int idx = 0;
        for (Node *cur = m_head; cur != nullptr; cur = cur->next, ++idx) {
            if (cur == node) {
                return idx;
            }
        }
        return -1;
    }

    QVector<T> toVector() const
    {
        QVector<T> result;
        result.reserve(m_size);
        for (Node *cur = m_head; cur != nullptr; cur = cur->next) {
            result.append(cur->value);
        }
        return result;
    }

    void clear()
    {
        Node *cur = m_head;
        while (cur) {
            Node *nxt = cur->next;
            delete cur;
            cur = nxt;
        }
        m_head = nullptr;
        m_tail = nullptr;
        m_size = 0;
    }

    bool verifyInvariants() const
    {
        if (m_size == 0) {
            return m_head == nullptr && m_tail == nullptr;
        }
        if (!m_head || !m_tail || m_head->prev != nullptr || m_tail->next != nullptr) {
            return false;
        }
        int count = 0;
        Node *prev = nullptr;
        for (Node *cur = m_head; cur != nullptr; cur = cur->next) {
            if (cur->prev != prev) {
                return false;
            }
            prev = cur;
            ++count;
            if (count > m_size) {
                return false;
            }
        }
        return count == m_size && prev == m_tail;
    }

private:
    Node *m_head = nullptr;
    Node *m_tail = nullptr;
    int m_size = 0;
};
