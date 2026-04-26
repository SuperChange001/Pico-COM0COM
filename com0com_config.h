#ifndef COM0COM_CONFIG_H
#define COM0COM_CONFIG_H

#ifndef COM0COM_CDC_COUNT
#define COM0COM_CDC_COUNT 4
#endif

#if COM0COM_CDC_COUNT != 2 && COM0COM_CDC_COUNT != 4
#error "COM0COM_CDC_COUNT must be 2 or 4"
#endif

#ifndef COM0COM_USB_VID
#define COM0COM_USB_VID 0xCAFE
#endif

#ifndef COM0COM_USB_PID
#if COM0COM_CDC_COUNT == 2
#define COM0COM_USB_PID 0x4012
#else
#define COM0COM_USB_PID 0x4014
#endif
#endif

#ifndef COM0COM_ROUTE_CDC0
#define COM0COM_ROUTE_CDC0 1
#endif

#ifndef COM0COM_ROUTE_CDC1
#define COM0COM_ROUTE_CDC1 0
#endif

#ifndef COM0COM_ROUTE_CDC2
#define COM0COM_ROUTE_CDC2 3
#endif

#ifndef COM0COM_ROUTE_CDC3
#define COM0COM_ROUTE_CDC3 2
#endif

#if COM0COM_CDC_COUNT == 2
#define COM0COM_ROUTE_MAP { \
    COM0COM_ROUTE_CDC0,     \
    COM0COM_ROUTE_CDC1      \
}
#else
#define COM0COM_ROUTE_MAP { \
    COM0COM_ROUTE_CDC0,     \
    COM0COM_ROUTE_CDC1,     \
    COM0COM_ROUTE_CDC2,     \
    COM0COM_ROUTE_CDC3      \
}
#endif

#if COM0COM_ROUTE_CDC0 < 0 || COM0COM_ROUTE_CDC0 >= COM0COM_CDC_COUNT
#error "COM0COM_ROUTE_CDC0 must name an existing CDC index"
#endif

#if COM0COM_ROUTE_CDC1 < 0 || COM0COM_ROUTE_CDC1 >= COM0COM_CDC_COUNT
#error "COM0COM_ROUTE_CDC1 must name an existing CDC index"
#endif

#if COM0COM_ROUTE_CDC0 == 0 || COM0COM_ROUTE_CDC1 == 1
#error "COM0COM routes cannot point a CDC port at itself"
#endif

#if COM0COM_ROUTE_CDC0 != 1 || COM0COM_ROUTE_CDC1 != 0
#if COM0COM_CDC_COUNT == 2
#error "COM0COM_CDC_COUNT=2 requires CDC0 <-> CDC1"
#endif
#endif

#if COM0COM_CDC_COUNT == 4
#if COM0COM_ROUTE_CDC2 < 0 || COM0COM_ROUTE_CDC2 >= COM0COM_CDC_COUNT
#error "COM0COM_ROUTE_CDC2 must name an existing CDC index"
#endif

#if COM0COM_ROUTE_CDC3 < 0 || COM0COM_ROUTE_CDC3 >= COM0COM_CDC_COUNT
#error "COM0COM_ROUTE_CDC3 must name an existing CDC index"
#endif

#if COM0COM_ROUTE_CDC2 == 2 || COM0COM_ROUTE_CDC3 == 3
#error "COM0COM routes cannot point a CDC port at itself"
#endif

#if COM0COM_ROUTE_CDC0 == 1 && COM0COM_ROUTE_CDC1 != 0
#error "COM0COM route CDC0 -> CDC1 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC0 == 2 && COM0COM_ROUTE_CDC2 != 0
#error "COM0COM route CDC0 -> CDC2 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC0 == 3 && COM0COM_ROUTE_CDC3 != 0
#error "COM0COM route CDC0 -> CDC3 must be symmetric"
#endif

#if COM0COM_ROUTE_CDC1 == 0 && COM0COM_ROUTE_CDC0 != 1
#error "COM0COM route CDC1 -> CDC0 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC1 == 2 && COM0COM_ROUTE_CDC2 != 1
#error "COM0COM route CDC1 -> CDC2 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC1 == 3 && COM0COM_ROUTE_CDC3 != 1
#error "COM0COM route CDC1 -> CDC3 must be symmetric"
#endif

#if COM0COM_ROUTE_CDC2 == 0 && COM0COM_ROUTE_CDC0 != 2
#error "COM0COM route CDC2 -> CDC0 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC2 == 1 && COM0COM_ROUTE_CDC1 != 2
#error "COM0COM route CDC2 -> CDC1 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC2 == 3 && COM0COM_ROUTE_CDC3 != 2
#error "COM0COM route CDC2 -> CDC3 must be symmetric"
#endif

#if COM0COM_ROUTE_CDC3 == 0 && COM0COM_ROUTE_CDC0 != 3
#error "COM0COM route CDC3 -> CDC0 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC3 == 1 && COM0COM_ROUTE_CDC1 != 3
#error "COM0COM route CDC3 -> CDC1 must be symmetric"
#endif
#if COM0COM_ROUTE_CDC3 == 2 && COM0COM_ROUTE_CDC2 != 3
#error "COM0COM route CDC3 -> CDC2 must be symmetric"
#endif
#endif

#endif
