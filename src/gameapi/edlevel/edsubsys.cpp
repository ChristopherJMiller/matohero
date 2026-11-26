#include "edlevel/edsubsys.h"

/* The one subsystem the PC build registers (the special object manager's EdSubSystem base,
 * just before its class interface at 0x6c7ebc), as raw storage until that class is laid out
 * from its start. */
extern "C" char SpecialObjectManagerSub[0x10];

// FUNCTION: BIONICLE 0x5280f0
void EdSystem::Reset(VARIPTR &mem, VARIPTR &end) {
    EdSubSystem *sub;

    for (sub = head; sub != NULL; sub = sub->next) {
        sub->Reset(mem, end);
    }
}

// FUNCTION: BIONICLE 0x528120
void EdSystem::Render() {
    EdSubSystem *sub;

    for (sub = head; sub != NULL; sub = sub->next) {
        sub->Render();
    }
}

// FUNCTION: BIONICLE 0x528140
void EdSystem::Initalise(VARIPTR &mem, VARIPTR &end, int editmode) {
    EdSubSystem *sub;
    EdSubSystem *link;

    link = (EdSubSystem *)SpecialObjectManagerSub;
    link->next = NULL;
    link->prev = tail;
    if (tail != NULL) {
        tail->next = link;
    }
    tail = link;
    if (head == NULL) {
        head = link;
    }
    count++;
    for (sub = head; sub != NULL; sub = sub->next) {
        sub->Initialise(mem, end, editmode);
    }
}
