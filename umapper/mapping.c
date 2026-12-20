
#include "mapping.h"
#include "keys.h"

static void release_modifiers(modifier_set mask, event_callback_t *cb, void *data) {
  if (mask & LEFT_SHIFT_MASK) cb(data, RELEASED, KC_LSFT);
  if (mask & RIGHT_SHIFT_MASK) cb(data, RELEASED, KC_RSFT);
  if (mask & LEFT_CTRL_MASK) cb(data, RELEASED, KC_LCTL);
  if (mask & RIGHT_CTRL_MASK) cb(data, RELEASED, KC_RCTL);
  if (mask & LEFT_ALT_MASK) cb(data, RELEASED, KC_LALT);
  if (mask & RIGHT_ALT_MASK) cb(data, RELEASED, KC_RALT);
  if (mask & LEFT_META_MASK) cb(data, RELEASED, KC_LGUI);
  if (mask & RIGHT_META_MASK) cb(data, RELEASED, KC_RGUI);
}

static void press_modifiers(modifier_set mask, event_callback_t *cb, void *data) {
  if (mask & LEFT_SHIFT_MASK) cb(data, PRESSED, KC_LSFT);
  if (mask & RIGHT_SHIFT_MASK) cb(data, PRESSED, KC_RSFT);
  if (mask & LEFT_CTRL_MASK) cb(data, PRESSED, KC_LCTL);
  if (mask & RIGHT_CTRL_MASK) cb(data, PRESSED, KC_RCTL);
  if (mask & LEFT_ALT_MASK) cb(data, PRESSED, KC_LALT);
  if (mask & RIGHT_ALT_MASK) cb(data, PRESSED, KC_RALT);
  if (mask & LEFT_META_MASK) cb(data, PRESSED, KC_LGUI);
  if (mask & RIGHT_META_MASK) cb(data, PRESSED, KC_RGUI);
}

// Records that k was pressed while the held modifiers were down, for requires_fresh
static void record_pressed_since(struct layout const *layout, struct state *state, key_code k) {
  modifier_set k_modifier_mask = 0;
  if (k < layout->num_keys && layout->key_definitions[k].style == modifier_key_style) {
    k_modifier_mask = layout->key_definitions[k].modifier_key.modifier_mask;
  }
  
  for (uint8_t i=0; i<state->num_pressed_modifiers; i++) {
    struct pressed_modifier *p = &state->pressed_modifiers[i];
    if (k_modifier_mask != 0) {
      p->since_modifier_mask |= k_modifier_mask;
    }
    else if (p->since_key == 0) {
      p->since_key = k;
    }
    else if (p->since_key != k) {
      p->since_several_keys = true;
    }
  }
}

// A mapping's requires_fresh modifiers are fresh if every key pressed since
// they went down is one of the mapping's own modifiers or its trigger k.
static bool is_fresh(struct state const *state, struct mapping const __flash *mapping, key_code k) {
  if (mapping->requires_fresh_modifiers == 0) {
    return true;
  }
  
  for (uint8_t i=0; i<state->num_pressed_modifiers; i++) {
    struct pressed_modifier const *p = &state->pressed_modifiers[i];
    if (p->modifier_mask & mapping->requires_fresh_modifiers) {
      if (p->since_modifier_mask & ~mapping->from_modifiers) return false;
      if (p->since_several_keys) return false;
      if (p->since_key != 0 && p->since_key != k) return false;
    }
  }
  
  return true;
}

static bool is_absorption_exempt(struct layout const *layout, struct state const *state, key_code k) {
  if (state->absorbed_trigger == k) {
    return true;
  }
  for (uint8_t i=0; i<state->absorbed_except_next_count; i++) {
    if (layout->except_next_keys[state->absorbed_except_next_start + i] == k) {
      return true;
    }
  }
  return false;
}

static void add_action_mapping(struct state *state, key_code k, struct mapping const __flash *mapping, bool absorption_exempt, event_callback_t *cb, void *data) {
  modifier_set allowed_modifiers = 0;
  for (uint8_t i=0; i<state->num_pressed_modifiers; i++) {
    if ((state->pressed_modifiers[i].modifier_mask & mapping->from_modifiers) == 0) {
      allowed_modifiers |= state->pressed_modifiers[i].output_modifier_mask;
    }
  }
  
  release_modifiers(state->output_modifier_mask & ~allowed_modifiers & ~mapping->to_modifiers, cb, data);
  state->output_modifier_mask &= ~(~allowed_modifiers & ~mapping->to_modifiers);
  
  if (state->has_pressed_action_key) {
    release_modifiers(state->pressed_action_key.to_modifiers & ~mapping->to_modifiers & ~state->output_modifier_mask, cb, data);
    state->pressed_action_key.to_modifiers &= ~(~mapping->to_modifiers & ~state->output_modifier_mask);
    if (!state->pressed_action_key.action_released) {
      cb(data, RELEASED, state->pressed_action_key.to_action);
    }
  }
  
  press_modifiers(mapping->to_modifiers & ~state->output_modifier_mask, cb, data);
  cb(data, PRESSED, mapping->to_action);
  
  state->has_pressed_action_key = true;
  state->pressed_action_key.to_action = mapping->to_action;
  state->pressed_action_key.to_modifiers = mapping->to_modifiers;
  state->pressed_action_key.trigger = k;
  state->pressed_action_key.action_released = false;
  
  if (mapping->flags & MAPPING_NO_REPEAT) {
    // Release at once so the host never sees the key held down. The output
    // modifiers stay down until the trigger key is released.
    cb(data, RELEASED, mapping->to_action);
    state->pressed_action_key.action_released = true;
  }
  
  if (mapping->from_absorbing_modifiers != 0) {
    state->has_absorbed_set = true;
    state->absorbed_set = mapping->from_absorbing_modifiers;
    state->absorbed_trigger = k;
    state->absorbed_except_next_start = mapping->except_next_start;
    state->absorbed_except_next_count = mapping->except_next_count;
  }
  else if (absorption_exempt) {
    // An exempt key whose own mapping absorbs nothing: the absorbed
    // modifiers become ordinary held modifiers again.
    state->has_absorbed_set = false;
  }
}

static void add_modifier(struct state *state, key_code k, struct modifier_key const __flash *modifier_key, event_callback_t *cb, void *data) {
  if (state->num_pressed_modifiers < MAX_MODIFIERS) {
    int i = state->num_pressed_modifiers;
    
    state->pressed_modifiers[i].input_key = k;
    state->pressed_modifiers[i].modifier_mask = modifier_key->modifier_mask;
    state->pressed_modifiers[i].output_modifier_mask = modifier_key->output_modifier_mask;
    state->pressed_modifiers[i].since_modifier_mask = 0;
    state->pressed_modifiers[i].since_key = 0;
    state->pressed_modifiers[i].since_several_keys = false;
    state->pressed_modifier_mask |= modifier_key->modifier_mask;
      
    state->num_pressed_modifiers += 1;
  }
  
  if (state->num_pressed_output_modifiers < MAX_MODIFIERS) {
    int i = state->num_pressed_output_modifiers;
    
    state->pressed_output_modifiers[i].input_key = k;
    state->pressed_output_modifiers[i].output_modifier_mask = modifier_key->output_modifier_mask;
    press_modifiers(modifier_key->output_modifier_mask & ~state->output_modifier_mask, cb, data);
    state->output_modifier_mask |= modifier_key->output_modifier_mask;
    
    state->num_pressed_output_modifiers += 1;
  }
}

static void newly_press(struct layout const *layout, struct state *state, key_code k, event_callback_t *cb, void *data) {
  record_pressed_since(layout, state, k);
  
  if (k >= layout->num_keys) {
    cb(data, PRESSED, k);
    return;
  }
  
  bool absorption_exempt = false;
  if (state->has_absorbed_set && is_absorption_exempt(layout, state, k)) {
    absorption_exempt = true;
  }
  else if (state->has_absorbed_set) {
    if (state->pressed_modifier_mask & state->absorbed_set) {
      for (uint8_t i=0; i<state->num_pressed_modifiers; i++) {
        if (state->pressed_modifiers[i].modifier_mask & state->absorbed_set) {
          release_modifiers(state->output_modifier_mask & state->pressed_modifiers[i].output_modifier_mask, cb, data);
          state->output_modifier_mask &= ~state->pressed_modifiers[i].output_modifier_mask;
        }
      }
    }
    
    state->pressed_modifier_mask &= ~state->absorbed_set;
    state->has_absorbed_set = false;
  }
  
  if (layout->key_definitions[k].style == pass_through_key_style) {
    if (absorption_exempt) {
      state->has_absorbed_set = false;
    }
    cb(data, PRESSED, k);
  }
  else if (layout->key_definitions[k].style == action_key_style) {
    struct umapper_action_key const __flash *action_key = &layout->key_definitions[k].action_key;
    for (uint16_t i=action_key->mappings_start; i<action_key->mappings_end; i++) {
      struct mapping const __flash *m = layout->mappings + i;
      if (!(m->from_modifiers & ~state->pressed_modifier_mask) && is_fresh(state, m, k)) {
        add_action_mapping(state, k, m, absorption_exempt, cb, data);
        break;
      }
    }
  }
  else if (layout->key_definitions[k].style == modifier_key_style) {
    add_modifier(state, k, &layout->key_definitions[k].modifier_key, cb, data);
  }
}

static void do_press(struct layout const *layout, struct state *state, key_code k, event_callback_t *cb, void *data) {
  if (!state->input_pressed_keys[k]) {
    state->input_pressed_keys[k] = true;
    newly_press(layout, state, k, cb, data);
  }
}

static void remove_action_mapping(struct state *state, key_code k, struct umapper_action_key const __flash *action_key, event_callback_t *cb, void *data) {
  if (state->has_pressed_action_key) {
    if (state->pressed_action_key.trigger == k) {
      if (!state->pressed_action_key.action_released) {
        cb(data, RELEASED, state->pressed_action_key.to_action);
      }
      release_modifiers(state->pressed_action_key.to_modifiers & ~state->output_modifier_mask, cb, data);
      state->has_pressed_action_key = false;
    }
  }
}

static void remove_modifier(struct state *state, key_code k, struct modifier_key const __flash *modifier_key, event_callback_t *cb, void *data) {
  for (uint8_t i=0; i<state->num_pressed_modifiers; i++) {
    if (state->pressed_modifiers[i].input_key == k) {
      for (uint8_t j=i+1; j<state->num_pressed_modifiers; j++) {
        state->pressed_modifiers[j-1] = state->pressed_modifiers[j];
      }
      
      state->num_pressed_modifiers -= 1;
      
      modifier_set new_mask = 0;
      for (uint8_t j=0; j<state->num_pressed_modifiers; j++) {
        new_mask |= state->pressed_modifiers[j].modifier_mask;
      }
      
      state->pressed_modifier_mask = new_mask;
      
      break;
    }
  }
  
  for (uint8_t i=0; i<state->num_pressed_output_modifiers; i++) {
    if (state->pressed_output_modifiers[i].input_key == k) {
      for (uint8_t j=i+1; j<state->num_pressed_output_modifiers; j++) {
        state->pressed_output_modifiers[j-1].input_key = state->pressed_output_modifiers[j].input_key;
        state->pressed_output_modifiers[j-1].output_modifier_mask = state->pressed_output_modifiers[j].output_modifier_mask;
      }
      
      state->num_pressed_output_modifiers -= 1;
      
      modifier_set old_mask = state->output_modifier_mask;
      modifier_set new_mask = 0;
      for (uint8_t j=0; j<state->num_pressed_output_modifiers; j++) {
        new_mask |= state->pressed_output_modifiers[j].output_modifier_mask;
      }
      new_mask &= old_mask;
      
      state->output_modifier_mask = new_mask;

      // This releases output modifiers even if the held action key needs them.
      // E.g. hold Left Shift, press Q (sends LSHIFT + ;), then let go of Shift
      // while still holding Q: LSHIFT is released at once, so auto-repeat
      // switches from ':' to ';', the same as an ordinary keyboard.
      //
      // Releasing old_mask & ~(new_mask | state->pressed_action_key.to_modifiers)
      // instead (when has_pressed_action_key) would keep LSHIFT down until Q is
      // released; remove_action_mapping() already releases it then. That fits
      // umapper's model of a key press owning its modifiers, but is untested.
      release_modifiers(old_mask & ~new_mask, cb, data);
      
      break;
    }
  }
}

static void newly_release(struct layout const *layout, struct state *state, key_code k, event_callback_t *cb, void *data) {
  if (k >= layout->num_keys) {
    cb(data, RELEASED, k);
    return;
  }
  
  if (layout->key_definitions[k].style == pass_through_key_style) {
    cb(data, RELEASED, k);
  }
  else if (layout->key_definitions[k].style == action_key_style) {
    struct umapper_action_key const __flash *action_key = &layout->key_definitions[k].action_key;
    remove_action_mapping(state, k, action_key, cb, data);
  }
  else if (layout->key_definitions[k].style == modifier_key_style) {
    remove_modifier(state, k, &layout->key_definitions[k].modifier_key, cb, data);
  }
}

static void do_release(struct layout const *layout, struct state *state, key_code k, event_callback_t *cb, void *data) {
  if (state->input_pressed_keys[k]) {
    state->input_pressed_keys[k] = false;
    newly_release(layout, state, k, cb, data);
  }
}

void step(struct layout const *layout, struct state *state, enum event_type t, key_code k, event_callback_t *cb, void *data) {
  if (t == PRESSED) {
    do_press(layout, state, k, cb, data);
  }
  else {
    do_release(layout, state, k, cb, data);
  }
}

