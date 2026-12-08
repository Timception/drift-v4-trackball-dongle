#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
struct device { int id; } enc, port;
struct gpio_dt_spec { const struct device *port; unsigned pin; unsigned dt_flags; };
struct sensor_value { int val1, val2; };
enum pm_device_action { PM_DEVICE_ACTION_SUSPEND, PM_DEVICE_ACTION_RESUME, OTHER };
#define DT_NODELABEL(x) 1
#define DT_NODE_HAS_STATUS(n,s) 1
#define DEVICE_DT_GET(n) (&enc)
#define a_gpios 0
#define b_gpios 1
#define GPIO_DT_SPEC_GET(n,p) { &port, p, 16 }
#define GPIO_INPUT 1
#define GPIO_DISCONNECTED 0
#define GPIO_INT_EDGE_BOTH 2
#define GPIO_INT_DISABLE 0
#define SENSOR_CHAN_ROTATION 1
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define ARG_UNUSED(x) (void)(x)
#define CONFIG_EC11_TRIGGER_GLOBAL_THREAD 1
#define CONFIG_SENSOR_INIT_PRIORITY 90
#define IS_ENABLED(x) (x)
#define BUILD_ASSERT(x,m) _Static_assert(x,m)
#define PM_DEVICE_DEFINE(n,f)
#define DEVICE_DEFINE(...)
static int pins[2], irqs[2], calls, fail_at, fetched, cleared;
static bool ready = true;
static int should_fail(void) { return ++calls == fail_at ? -EIO : 0; }
static bool device_is_ready(const struct device *d) { (void)d; return ready; }
static int gpio_pin_configure(const struct device *p, unsigned pin, unsigned flags) {
    (void)p; int e=should_fail(); if(e) return e; pins[pin]=flags; return 0;
}
static int gpio_pin_configure_dt(const struct gpio_dt_spec *p, unsigned flags) {
    return gpio_pin_configure(p->port,p->pin,flags|p->dt_flags);
}
static int gpio_pin_interrupt_configure_dt(const struct gpio_dt_spec *p, unsigned flags) {
    int e=should_fail(); if(e) return e; irqs[p->pin]=flags; return 0;
}
static int sensor_sample_fetch(const struct device *d) {
    (void)d; assert(pins[0]==17 && pins[1]==17); assert(!irqs[0] && !irqs[1]);
    int e=should_fail(); if(e) return e; fetched++; return 0;
}
static int sensor_channel_get(const struct device *d, int chan, struct sensor_value *v) {
    (void)d;(void)chan;(void)v; assert(fetched>cleared);
    int e=should_fail(); if(e) return e; cleared++; return 0;
}
#include "encoder_power.c"
static void reset(void) {
    pins[0]=pins[1]=17; irqs[0]=irqs[1]=2;
    calls=fail_at=fetched=cleared=0; ready=true;
}
int main(void) {
    reset(); assert(encoder_power_init(NULL)==0); assert(calls==0);
    ready=false; assert(encoder_power_init(NULL)==-ENODEV);
    reset(); assert(encoder_power_action(NULL,OTHER)==-ENOTSUP); assert(calls==0);
    reset(); assert(encoder_power_action(NULL,PM_DEVICE_ACTION_SUSPEND)==0);
    assert(!pins[0] && !pins[1] && !irqs[0] && !irqs[1]);
    assert(encoder_power_action(NULL,PM_DEVICE_ACTION_RESUME)==0);
    assert(pins[0]==17 && pins[1]==17 && irqs[0]==2 && irqs[1]==2);
    assert(fetched==1 && cleared==1);
    for(int i=1;i<=4;i++) {
        reset(); fail_at=i;
        assert(encoder_power_action(NULL,PM_DEVICE_ACTION_SUSPEND)==-EIO);
        assert(pins[0]==17 && pins[1]==17 && irqs[0]==2 && irqs[1]==2);
    }
    puts("PASS: init, unsupported actions, suspend, resume, and four suspend-failure rollbacks");
}
