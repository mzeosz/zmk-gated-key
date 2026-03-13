#define DT_DRV_COMPAT zmk_behavior_gated_key

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>

#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/behavior.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define ZMK_BHV_GATED_KEY_KEY_NOT_USED 99999
#define ZMK_BHV_GATED_KEY_MAX_KEYS     CONFIG_ZMK_BEHAVIOR_GATED_KEY_MAX_KEYS

enum action {
    PRESS,
    GATE,
};

struct gated_key_counts {
        uint32_t key_code;
        int pressed_cnt;
        int inhibit_cnt;
};

struct gated_key_counts gated_keys[ZMK_BHV_GATED_KEY_MAX_KEYS] = {0};

struct behavior_gated_key_config {
    enum action action;
};


static struct gated_key_counts *find_key_counts(uint32_t key_code) {
    for( int i=0; i < ZMK_BHV_GATED_KEY_MAX_KEYS; i++ ) {
        struct gated_key_counts *gated_key = &gated_keys[i];

        if(gated_key->key_code == ZMK_BHV_GATED_KEY_KEY_NOT_USED) {
            gated_key->key_code = key_code;
            gated_key->pressed_cnt = 0;
            gated_key->inhibit_cnt = 0;
            return gated_key;
        } else if(gated_key->key_code == key_code) {
            return gated_key;
        }
    }

    return NULL;
}


static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    LOG_DBG("position %d keycode 0x%02X", event.position, binding->param1);


    struct gated_key_counts * counts = find_key_counts(binding->param1);
    if( counts == NULL ) return -ENOSPC;

    bool was_pressed = counts->pressed_cnt > 0;
    bool was_inhibited = counts->inhibit_cnt > 0;

    bool will_press = !was_pressed && !was_inhibited; //will need to send the code since not inhbited nor already pressed
    bool will_inhibit = was_pressed && !was_inhibited; //will need to inhibit since already pressed but not inhibited


    const struct behavior_gated_key_config *cfg =
        zmk_behavior_get_binding(binding->behavior_dev)->config;

    switch(cfg->action) {
        case PRESS:
            counts->pressed_cnt++;
            will_inhibit=false; //will not inhibit for sure since this action is trying to press
            break;
        case GATE:
            counts->inhibit_cnt++;
            will_press =false; //will not press for sure since this action is trying to inhibt
            break;
        default:
            return -ENOTSUP;
    };

    if( will_press )
        return raise_zmk_keycode_state_changed_from_encoded(binding->param1, true, event.timestamp);
    else if( will_inhibit )
        return raise_zmk_keycode_state_changed_from_encoded(binding->param1, false, event.timestamp);
    else
        return ZMK_BEHAVIOR_OPAQUE;

}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    LOG_DBG("position %d keycode 0x%02X", event.position, binding->param1);

    struct gated_key_counts * counts = find_key_counts(binding->param1);
    if( counts == NULL ) return -ENOSPC;

    bool was_pressed = counts->pressed_cnt > 0;
    bool was_inhibited = counts->inhibit_cnt > 0;

    bool will_press = was_inhibited && was_pressed; //will need to send the code since pressed but inhibited
    bool will_cancel = !was_inhibited && was_pressed; //will need to cancel the code since already pressed but not inhibited


    const struct behavior_gated_key_config *cfg =
        zmk_behavior_get_binding(binding->behavior_dev)->config;

    switch(cfg->action) {
        case PRESS:
            if(--counts->pressed_cnt > 0) will_cancel = false; //cannot cancel because we still want the key pressed
            else will_press = false; //cannot press because we are at 0
            break;
        case GATE:
            if(--counts->inhibit_cnt > 0) will_press = false; //cannot press no matter what since still inhibited
            break;
        default:
            return -ENOTSUP;
    };

    if( will_press )
        return raise_zmk_keycode_state_changed_from_encoded(binding->param1, true, event.timestamp);
    else if( will_cancel )
        return raise_zmk_keycode_state_changed_from_encoded(binding->param1, false, event.timestamp);
    else
        return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_gated_key_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
};


static int behavior_gated_key_init(const struct device *dev) {
    static bool init_first_run = true;

    if (init_first_run) {
        for (int i = 0; i < ZMK_BHV_GATED_KEY_MAX_KEYS; i++) {
            gated_keys[i].key_code = ZMK_BHV_GATED_KEY_KEY_NOT_USED;
        }
    }
    init_first_run = false;
    return 0;
}


#define GKP_INST(n)                                                                                 \
static const struct behavior_gated_key_config behavior_gated_key_config_##n = { \
        .action = DT_ENUM_IDX(DT_DRV_INST(n), action),                                              \
    };                                                                                              \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_gated_key_init, NULL, NULL, &behavior_gated_key_config_##n, POST_KERNEL, \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_gated_key_driver_api);

DT_INST_FOREACH_STATUS_OKAY(GKP_INST)

