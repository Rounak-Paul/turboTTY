#include "core/event.h"

#include <string.h>

void event_bus_init(EventBus *bus)
{
    memset(bus, 0, sizeof *bus);
}

bool event_bus_subscribe(EventBus *bus, EventType type, EventHandler handler, void *context)
{
    if (type >= EVENT_TYPE_COUNT || !handler || bus->counts[type] >= EVENT_MAX_SUBSCRIBERS)
        return false;
    bus->subscribers[type][bus->counts[type]++] = (EventSubscriber){handler, context};
    return true;
}

void event_bus_publish(const EventBus *bus, const Event *event)
{
    if (!bus || event->type >= EVENT_TYPE_COUNT)
        return;
    for (int i = 0; i < bus->counts[event->type]; i++) {
        const EventSubscriber *subscriber = &bus->subscribers[event->type][i];
        subscriber->handler(subscriber->context, event);
    }
}
