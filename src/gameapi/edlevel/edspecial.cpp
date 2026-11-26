#include "edlevel/edcontrol.h"

#include <stdio.h>

/* The editor's placed special objects (PS2: edlevel/edspecial.cpp). */

// FUNCTION: BIONICLE 0x502810
int SpecialObjectManager::GetNumObjects() {
    return count;
}

// FUNCTION: BIONICLE 0x502820
void *SpecialObjectManager::GetNextObject(void *ptr) {
    if (ptr == NULL) {
        return head;
    }
    return ((SpecialInstance *)ptr)->next;
}

// FUNCTION: BIONICLE 0x502840
void *SpecialObjectManager::CreateObject() {
    SpecialInstance *obj;

    if (NextObjId >= MaxInstances) {
        return NULL;
    }
    obj = new SpecialInstance();
    if (obj != NULL) {
        obj->next = NULL;
        obj->prev = tail;
        if (tail != NULL) {
            tail->next = obj;
        }
        tail = obj;
        if (head == NULL) {
            head = obj;
        }
        count++;
        // STRING: BIONICLE 0x5dbfc8
        sprintf(obj->name, "object%d", NextObjId++);
    }
    return obj;
}

// FUNCTION: BIONICLE 0x503250
EdObjectNameControl::EdObjectNameControl() {
    nearest = NULL;
}
