#include "message.h"

#include <limits.h>

void msglist_init(MessageList *list)
{
    if (list != NULL) {
        memset(list, 0, sizeof(*list));
    }
}

static void message_free(Message *m)
{
    if (m == NULL) {
        return;
    }
    a98_free(m->content);
    a98_free(m->tool_calls_json);
    a98_free(m->tool_call_id);
    a98_free(m->name);
    m->content = NULL;
    m->tool_calls_json = NULL;
    m->tool_call_id = NULL;
    m->name = NULL;
}

void msglist_free(MessageList *list)
{
    int i;

    if (list == NULL) {
        return;
    }
    for (i = 0; i < list->count; i++) {
        message_free(&list->items[i]);
    }
    a98_free(list->items);
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

void msglist_clear(MessageList *list)
{
    int i;

    if (list == NULL) {
        return;
    }
    for (i = 0; i < list->count; i++) {
        message_free(&list->items[i]);
    }
    list->count = 0;
}

static Message *msglist_new(MessageList *list)
{
    Message *m;

    if (list == NULL) {
        return NULL;
    }
    if (list->count == list->cap) {
        int cap;
        Message *items;

        /* Guard the doubling so a huge cap cannot wrap to a negative value
         * and turn the allocation size into nonsense. */
        if (list->cap > INT_MAX / 2) {
            return NULL;
        }
        cap = list->cap ? list->cap * 2 : 16;
        items = (Message *)a98_realloc(list->items,
                                       (size_t)cap * sizeof(Message));
        if (items == NULL) {
            return NULL;
        }
        list->items = items;
        list->cap = cap;
    }
    m = &list->items[list->count++];
    memset(m, 0, sizeof(*m));
    return m;
}

Message *msglist_add(MessageList *list, MsgRole role, const char *content)
{
    Message *m = msglist_new(list);
    if (m == NULL) {
        return NULL;
    }
    m->role = role;
    m->content = a98_strdup(content ? content : "");
    if (m->content == NULL) {
        list->count--;             /* roll back the slot */
        return NULL;
    }
    return m;
}

Message *msglist_add_assistant(MessageList *list, const char *content,
                               const char *tool_calls_json)
{
    Message *m = msglist_new(list);
    if (m == NULL) {
        return NULL;
    }
    m->role = MSG_ASSISTANT;
    m->content = a98_strdup(content ? content : "");
    if (m->content == NULL) {
        list->count--;
        return NULL;
    }
    if (tool_calls_json != NULL && tool_calls_json[0] != '\0') {
        m->tool_calls_json = a98_strdup(tool_calls_json);
        if (m->tool_calls_json == NULL) {
            a98_free(m->content);
            list->count--;
            return NULL;
        }
    }
    return m;
}

Message *msglist_add_tool(MessageList *list, const char *tool_call_id,
                          const char *name, const char *content)
{
    Message *m = msglist_new(list);
    if (m == NULL) {
        return NULL;
    }
    m->role = MSG_TOOL;
    m->content = a98_strdup(content ? content : "");
    m->tool_call_id = a98_strdup(tool_call_id ? tool_call_id : "");
    m->name = a98_strdup(name ? name : "");
    if (m->content == NULL || m->tool_call_id == NULL || m->name == NULL) {
        a98_free(m->content);
        a98_free(m->tool_call_id);
        a98_free(m->name);
        list->count--;
        return NULL;
    }
    return m;
}

int msglist_compact(MessageList *list, const char *summary, int keep)
{
    int i, keep_from;
    Message compacted;

    if (list == NULL || keep < 0 || list->count <= keep) return 0;
    keep_from = list->count - keep;

    /* Build the summary message first.  Nothing in the list is touched until
     * the allocation succeeds, so an OOM here leaves the list fully intact
     * (no "freed but still counted" entries for context_bytes()/session
     * saving to trip over). */
    memset(&compacted, 0, sizeof(compacted));
    compacted.role = MSG_SYSTEM;
    compacted.content = a98_strdup(summary ? summary : "");
    if (compacted.content == NULL) return -1;

    /* Now free the messages being removed. */
    for (i = 0; i < keep_from; i++) {
        message_free(&list->items[i]);
    }

    /* Shift the kept tail down to index 1. */
    memmove(list->items + 1, list->items + keep_from,
            (size_t)keep * sizeof(Message));
    list->items[0] = compacted;
    list->count = keep + 1;
    return 0;
}

const char *msg_role_name(MsgRole role)
{
    switch (role) {
    case MSG_SYSTEM:
        return "system";
    case MSG_USER:
        return "user";
    case MSG_ASSISTANT:
        return "assistant";
    case MSG_TOOL:
        return "tool";
    default:
        return "user";
    }
}
