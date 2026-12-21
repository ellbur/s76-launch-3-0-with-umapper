
#pragma once

#include "layouts.h"
#include "event.h"

#ifdef __cplusplus
extern "C" {
#endif

struct pressed_modifier {
  key_code input_key;
  modifier_set modifier_mask;
  modifier_set output_modifier_mask;
  
  // What has been pressed since this modifier went down, for requires_fresh:
  // the internal modifiers of modifier keys, the one other key (0 if none),
  // and whether more than one other key was pressed.
  modifier_set since_modifier_mask;
  key_code since_key;
  bool since_several_keys;
};

struct pressed_output_modifier {
  key_code input_key;
  modifier_set output_modifier_mask;
};

struct pressed_action_key {
  key_code trigger;
  modifier_set to_modifiers;
  key_code to_action;
  // to_action was already released (MAPPING_NO_REPEAT)
  bool action_released;
};

struct state {
  bool input_pressed_keys[MAX_KEYS];
  
  modifier_set pressed_modifier_mask;
  uint8_t num_pressed_modifiers;
  struct pressed_modifier pressed_modifiers[MAX_MODIFIERS];
  
  modifier_set output_modifier_mask;
  uint8_t num_pressed_output_modifiers;
  struct pressed_output_modifier pressed_output_modifiers[MAX_MODIFIERS];
  
  bool has_pressed_action_key;
  struct pressed_action_key pressed_action_key;
  
  bool has_absorbed_set;
  modifier_set absorbed_set;
  key_code absorbed_trigger;
  // Keys exempt from absorbed_set if pressed next, besides absorbed_trigger
  uint16_t absorbed_except_next_start;
  uint8_t absorbed_except_next_count;
};

typedef void event_callback_t(void *data, enum event_type, key_code);

void step(struct layout const *layout, struct state *state, enum event_type t, key_code k, event_callback_t *cb, void *data);

#ifdef __cplusplus
}
#endif

