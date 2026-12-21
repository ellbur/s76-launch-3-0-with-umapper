
#include "main.h"

#include "layout-definitions.h"
#include "mapping.h"
#include "action.h"
#include "action_code.h"
#include "timer.h"

struct state state = { };

static void init_state(void) {
  state = (struct state){ 0 };
}

static void output_event_routine(void *data, enum event_type t, key_code k) {
  action_t action;
  action.code = ACTION_KEY(k);

  keyrecord_t record = {
    .event = {
      .pressed = (t == PRESSED),
      .time = timer_read(),
      .type = KEY_EVENT
    }
#ifndef NO_ACTION_TAPPING
    , .tap = {.count = 0}
#endif
  };

  process_action_default(&record, action);
}

void umapper_init(void) {
  init_state();
}

void umapper_process_key(uint16_t keycode, bool pressed) {
  struct layout our_layout = {
    .mappings = our_mappings,
    .key_definitions = our_key_definitions,
    .num_keys = our_num_keys,
    .except_next_keys = our_except_next_keys
  };

  if (keycode != 0 && keycode < our_num_keys) {
    step(&our_layout, &state, pressed ? PRESSED : RELEASED, (key_code)keycode, output_event_routine, 0);
  }
}

