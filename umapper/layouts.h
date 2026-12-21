
#pragma once

// On AVR, __flash is a GCC named address space (GNU C only) that keeps the
// layout tables in flash instead of copying them into RAM. On ARM, and for
// the tests on the host, const is enough.
#if !defined(__AVR__) && !defined(__flash)
#define __flash
#endif

#include "keys.h"
#include <inttypes.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_MODIFIERS 8

typedef uint8_t modifier_set;

#define LEFT_SHIFT_MASK 0x01
#define RIGHT_SHIFT_MASK 0x02
#define LEFT_CTRL_MASK 0x04
#define RIGHT_CTRL_MASK 0x08
#define LEFT_ALT_MASK 0x10
#define RIGHT_ALT_MASK 0x20
#define LEFT_META_MASK 0x40
#define RIGHT_META_MASK 0x80

#define MOD1_MASK 0x01
#define MOD2_MASK 0x02
#define MOD3_MASK 0x04
#define MOD4_MASK 0x08
#define MOD5_MASK 0x10
#define MOD6_MASK 0x20
#define MOD7_MASK 0x40
#define MOD8_MASK 0x80

// Mapping flags
// The output key is released as soon as it is pressed, so the host does not
// auto-repeat it (totalmapper's "repeat": "Disabled").
#define MAPPING_NO_REPEAT 0x01

struct mapping {
  modifier_set from_modifiers;
  modifier_set from_absorbing_modifiers;
  // Modifiers that must be fresh for this mapping to apply: since each went
  // down, no keys may have been pressed other than the mapping's own
  // modifiers and its trigger key (totalmapper's "requires_fresh").
  modifier_set requires_fresh_modifiers;
  modifier_set to_modifiers;
  key_code to_action;
  uint8_t flags;
  // Keys that, pressed right after this mapping, are exempt from its
  // absorbing (totalmapper's "absorbing": {"except_next": ...}). They are
  // layout->except_next_keys[except_next_start .. except_next_start+except_next_count].
  uint16_t except_next_start;
  uint8_t except_next_count;
};

enum key_style {
  pass_through_key_style = 0,
  action_key_style = 1,
  modifier_key_style = 2,
};

struct umapper_action_key {
  uint16_t mappings_start;
  uint16_t mappings_end;
};

struct modifier_key {
  modifier_set modifier_mask;
  modifier_set output_modifier_mask;
};

struct key_definition {
  enum key_style style;
  union {
    struct umapper_action_key action_key;
    struct modifier_key modifier_key;
  };
};

struct layout {
  int num_keys;
  struct mapping const __flash *mappings;
  struct key_definition const __flash *key_definitions;
  // May be null if no mapping has except_next keys
  key_code const __flash *except_next_keys;
};

#ifdef __cplusplus
}
#endif

