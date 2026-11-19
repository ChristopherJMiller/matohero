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

#endif
