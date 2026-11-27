#include "edlevel/edsubsys.h"
#include "edlevel/edcontrol.h"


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

    link = &theSpecialObjectManager;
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
