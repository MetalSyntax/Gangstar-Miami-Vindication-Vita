/**
 * @file  port_menu.c
 * @brief SELECT+START port options menu adapter delegating to shared
 *        menu-extras-vita (vita_menu.h) while keeping the Gangstar Miami
 *        port_menu.h interface intact.
 */

#include "utils/port_menu.h"
#include "utils/gamepad_actions.h"
#include "utils/perf_lod.h"
#include "utils/logger.h"
#include "reimpl/gl.h"
#include "vita_menu.h"

#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <string.h>
#include <vitaGL.h>

extern const unsigned char menu_font8x8[];
const struct {
    const unsigned char *glyphs;
} psvDebugScreenFont = { menu_font8x8 };

extern uint32_t vsync_interval; /* vitaGL (gxm.c): 1 = 60 Hz, 2 = 30 Hz */

#define GMV_MAX_ACTIONS 16
static vita_menu_action_t s_gmv_actions[GMV_MAX_ACTIONS];
static int s_gmv_num_actions = 0;
static int s_rear_touch_on = 1;
static int s_need_release = 0;
static uint32_t s_prev_buttons = 0;

static void sync_from_cfg(const vita_menu_config_t *cfg, void *ctx) {
    (void)ctx;
    if (!cfg) return;

    for (int i = 0; i < s_gmv_num_actions; i++) {
        gamepad_action_set_mask(i, cfg->bindings[i]);
    }
    gamepad_set_always_show(cfg->vbuttons_visible);
    vsync_interval = (cfg->fps_limit == 1) ? 2 : 1;
    gl_aspect_original = cfg->aspect_original ? 1 : 0;
    s_rear_touch_on = cfg->rear_touch ? 1 : 0;
}

void port_menu_init(void) {
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);

    int n = gamepad_action_count();
    if (n > GMV_MAX_ACTIONS) n = GMV_MAX_ACTIONS;
    s_gmv_num_actions = n;
    for (int i = 0; i < n; i++) {
        s_gmv_actions[i].label = gamepad_action_name(i);
        s_gmv_actions[i].default_mask = gamepad_action_default_mask(i);
        s_gmv_actions[i].user_id = i;
    }

    vita_menu_desc_t desc;
    memset(&desc, 0, sizeof(desc));
    desc.game_title = "GANGSTAR MIAMI VINDICATION";
    desc.data_slug = "gangstarmiamivindication";
    desc.app_version = "0.4.0";
    desc.github_repo = "MetalSyntax/Gangstar-Miami-Vindication-Vita";
    desc.base_w = 960;
    desc.base_h = 480;
    desc.capabilities = VITA_CAP_VBUTTONS |
                        VITA_CAP_REAR_TOUCH |
                        VITA_CAP_ASPECT |
                        VITA_CAP_MSAA |
                        VITA_CAP_SHADER |
                        VITA_CAP_FPS_LIMIT |
                        VITA_CAP_FPS_COUNTER |
                        VITA_CAP_POWER_PROFILE |
                        VITA_CAP_GITHUB_UPDATE |
                        VITA_CAP_GITHUB_ISSUE;
    desc.actions = s_gmv_actions;
    desc.num_actions = s_gmv_num_actions;
    desc.on_apply = sync_from_cfg;
    desc.user_ctx = NULL;

    vita_menu_init(&desc);
    sync_from_cfg(vita_menu_get_config(), NULL);

    l_note("[menu] menu-extras-vita ready (touch=%d fps30=%d aspectOrig=%d msaa=%d)",
           vita_menu_get_config()->vbuttons_visible,
           vita_menu_get_config()->fps_limit == 1,
           gl_aspect_original,
           vita_menu_get_config()->msaa);
}

uint32_t port_menu_rear_buttons(void) {
    if (!s_rear_touch_on)
        return 0;
    SceTouchData t;
    if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) < 0)
        return 0;
    uint32_t b = 0;
    for (int i = 0; i < (int)t.reportNum; i++) {
        int right = t.report[i].x >= 960, bottom = t.report[i].y >= 500;
        b |= bottom ? (right ? SCE_CTRL_R3 : SCE_CTRL_L3)
                    : (right ? SCE_CTRL_R2 : SCE_CTRL_L2);
    }
    return b;
}

int port_menu_active(void) {
    return vita_menu_active();
}

void port_menu_open(void) {
    SceCtrlData pad;
    memset(&pad, 0, sizeof(pad));
    sceCtrlPeekBufferPositive(0, &pad, 1);
    s_prev_buttons = pad.buttons;
    s_need_release = 1;
    vita_menu_open();
}

void port_menu_update(uint32_t pressed) {
    (void)pressed;
    SceCtrlData pad;
    SceTouchData touch;
    memset(&pad, 0, sizeof(pad));
    memset(&touch, 0, sizeof(touch));
    sceCtrlPeekBufferPositive(0, &pad, 1);
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1) < 1)
        touch.reportNum = 0;

    uint32_t held = pad.buttons | port_menu_rear_buttons();
    uint32_t edge = held & ~s_prev_buttons;
    s_prev_buttons = held;

    if (s_need_release) {
        if (held) {
            held = 0;
            edge = 0;
        } else {
            s_need_release = 0;
        }
    }

    vita_menu_update(held, edge, &touch);
}

void port_menu_draw(void) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    vita_menu_render();
    vita_menu_mark_stable();
}

void port_menu_render_overlays(void) {
    vita_menu_mark_stable();
    vita_menu_render();
}
