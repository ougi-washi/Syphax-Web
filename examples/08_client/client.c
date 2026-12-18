#include "client.h"

#include <string.h>

static sw_node schedule, details, title;
static sw_calendar_item draft;
static sw_id next_id = 2;

static sw_decision appointment(const sw_calendar_event* event, void* ctx) {
    (void)ctx;
    if (event->action == SW_CALENDAR_OPEN) {
        if (!sw_calendar_get(schedule, event->id, &draft)) return SW_REJECT;
    } else if (event->action == SW_CALENDAR_SELECT) {
        if (event->range.end_ms - event->range.start_ms > 3600000) {
            sw_calendar_show(schedule, SW_DAY, event->range.start_ms);
            return SW_ACCEPT;
        }
        draft = (sw_calendar_item){.range = event->range};
    } else {
        return SW_DEFAULT;
    }
    sw_set_text(sw_get("#heading"), draft.id ? "Edit appointment" : "New appointment");
    sw_set_value(title, draft.title ? draft.title : "");
    sw_set_hidden(sw_get("#delete"), !draft.id);
    sw_show_modal(details);
    return SW_ACCEPT;
}

static b8 save(const sw_event* event, void* ctx) {
    (void)ctx;
    if (event->submitter == sw_get("#cancel")) return false;
    b8 saved;
    if (event->submitter == sw_get("#delete")) {
        saved = sw_calendar_remove(schedule, draft.id);
    } else {
        if (!draft.id) draft.id = next_id++;
        draft.title = sw_value(title);
        saved = sw_calendar_put(schedule, &draft);
    }
    if (!saved) sw_notify("Could not update the schedule.", 3000);
    return !saved;
}

static b8 navigate(const sw_event* event, void* ctx) {
    (void)ctx;
    if (strcmp(event->id, "month") == 0) {
        sw_range range;
        if (sw_calendar_range(schedule, &range)) sw_calendar_show(schedule, SW_MONTH, range.start_ms);
    } else {
        sw_calendar_move(schedule, strcmp(event->id, "next") == 0 ? 1 : -1);
    }
    return true;
}

int main(void) {
    schedule = sw_get("#schedule");
    details = sw_get("#details");
    title = sw_get("#title");
    if (!sw_ui(SW_DOCUMENT, NULL) || !sw_calendar(schedule, &(sw_calendar_desc){
        .view = SW_MONTH, .time_zone = "Asia/Tokyo",
        .start_minute = 540, .end_minute = 1020, .movable = true, .resizable = true,
        .on_event = appointment
    })) {
        sw_notify("Calendar unavailable. This example requires browser support for Temporal.", 8000);
        return 1;
    }
    const sw_calendar_item sample = {
        .id = 1, .title = "Consultation · Room 2", .range = {1797552000000LL, 1797553800000LL}
    };
    return !(sw_calendar_show(schedule, SW_MONTH, sample.range.start_ms) &&
             sw_calendar_put(schedule, &sample) && sw_on("click", "nav button", navigate, NULL) &&
             sw_on("submit", "#editor", save, NULL));
}
