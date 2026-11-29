/* trail.c - the hunter's trail of breadcrumbs, a linked-list stack of rooms. */
#include <stdlib.h>

#include "defs.h"

int trail_push(struct TrailNode** top, struct Room* room)
{
    struct TrailNode* node = malloc(sizeof(*node));
    if (node == NULL)
        return C_ERR_ALLOC;
    node->room = room;
    node->next = *top;
    *top = node;
    return C_OK;
}

int trail_pop(struct TrailNode** top, struct Room** room)
{
    if (*top == NULL)
        return C_ERR_EMPTY;
    struct TrailNode* node = *top;
    *room = node->room;
    *top = node->next;
    free(node);
    return C_OK;
}

void trail_clear(struct TrailNode** top)
{
    while (*top != NULL) {
        struct TrailNode* next = (*top)->next;
        free(*top);
        *top = next;
    }
}
