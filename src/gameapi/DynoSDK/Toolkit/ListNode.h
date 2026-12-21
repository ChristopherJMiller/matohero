#ifndef DYNO_LISTNODE_H
#define DYNO_LISTNODE_H

/* The links of the Dyno SDK's intrusive lists (PS2 name). */
template <class T> struct ListNode {
    T *Next;
    T *Previous;

    ListNode() {
        Previous = 0;
        Next = 0;
    }
};

/* An intrusive list of ListNodes (PS2 name; the PS2 calls the members PushFront and so on). */
template <class T> struct LinkedList {
    T *Head;

    LinkedList() {
        Head = 0;
    }
    void AddHead(T *Node) {
        if (Node) {
            Node->Next = Head;
            Node->Previous = 0;
            if (Head) {
                Head->Previous = Node;
            }
            Head = Node;
        }
    }
    void Remove(T *Node) {
        if (Node) {
            if (Node->Next) {
                Node->Next->Previous = Node->Previous;
            }
            if (Node->Previous) {
                Node->Previous->Next = Node->Next;
            } else {
                Head = Node->Next;
            }
            Node->Next = 0;
            Node->Previous = 0;
        }
    }
};

#endif
