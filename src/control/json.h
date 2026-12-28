// json-glib com menos letras: J(o, "chave") anda para dentro.
#pragma once
#include <json-glib/json-glib.h>
static inline JsonNode *j_get(JsonNode *n, const char *k) { return n && JSON_NODE_HOLDS_OBJECT(n) ? json_object_get_member(json_node_get_object(n), k) : NULL; }
static inline int j_len(JsonNode *n) { return n && JSON_NODE_HOLDS_ARRAY(n) ? (int)json_array_get_length(json_node_get_array(n)) : 0; }
static inline JsonNode *j_at(JsonNode *n, int i) { return json_array_get_element(json_node_get_array(n), i); }
static inline const char *j_str(JsonNode *n, const char *k) { JsonNode *v = j_get(n, k); return v && JSON_NODE_HOLDS_VALUE(v) && json_node_get_value_type(v) == G_TYPE_STRING ? json_node_get_string(v) : ""; }
static inline double j_num(JsonNode *n, const char *k) { JsonNode *v = j_get(n, k); return v && JSON_NODE_HOLDS_VALUE(v) && json_node_get_value_type(v) != G_TYPE_STRING ? json_node_get_double(v) : 0; }
static inline int j_int(JsonNode *n, const char *k) { return (int)j_num(n, k); }
static inline bool j_bool(JsonNode *n, const char *k) { JsonNode *v = j_get(n, k); return v && JSON_NODE_HOLDS_VALUE(v) && json_node_get_boolean(v); }
