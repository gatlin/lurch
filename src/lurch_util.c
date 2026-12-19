#include <string.h>
#include <purple.h>

#include "axc.h"
#include "iq.h"

#include "lurch_util.h"

void lurch_util_axc_log_func(int level, const char * msg, size_t len, void * user_data) {
  (void) len;
  axc_context * ctx_p = (axc_context *) user_data;
  int log_level = axc_context_get_log_level(ctx_p);

  switch(level) {
    case AXC_LOG_ERROR:
      if (log_level >= AXC_LOG_ERROR) {
        purple_debug_error("lurch", "[AXC ERROR] %s\n", msg);
      }
      break;
    case AXC_LOG_WARNING:
      if (log_level >= AXC_LOG_WARNING) {
        purple_debug_warning("lurch", "[AXC WARNING] %s\n", msg);
      }
      break;
    case AXC_LOG_NOTICE:
      if (log_level >= AXC_LOG_NOTICE) {
        purple_debug_info("lurch", "[AXC NOTICE] %s\n", msg);
      }
      break;
    case AXC_LOG_INFO:
      if (log_level >= AXC_LOG_INFO) {
        purple_debug_info("lurch", "[AXC INFO] %s\n", msg);
      }
      break;
    case AXC_LOG_DEBUG:
      if (log_level >= AXC_LOG_DEBUG) {
        purple_debug_misc("lurch", "[AXC DEBUG] %s\n", msg);
      }
      break;
    default:
      purple_debug_misc("lurch", "[AXC %d] %s\n", level, msg);
      break;
  }
}

/**
 * Creates and initializes the axc context.
 *
 * @param uname The username.
 * @param ctx_pp Will point to an initialized axc context on success.
 * @return 0 on success, negative on error.
 */
int lurch_util_axc_get_init_ctx(char * uname, axc_context ** ctx_pp) {
  int ret_val = 0;
  char * err_msg_dbg = (void *) 0;

  axc_context * ctx_p = (void *) 0;
  char * db_fn = (void *) 0;

  ret_val = axc_context_create(&ctx_p);
  if (ret_val) {
    err_msg_dbg = g_strdup_printf("failed to create axc context");
    goto cleanup;
  }

  db_fn = lurch_util_uname_get_db_fn(uname, LURCH_DB_NAME_AXC);
  ret_val = axc_context_set_db_fn(ctx_p, db_fn, strlen(db_fn));
  if (ret_val) {
    err_msg_dbg = g_strdup_printf("failed to set axc db filename to %s", db_fn);
    goto cleanup;
  }

  if (purple_prefs_get_bool(LURCH_PREF_AXC_LOGGING)) {
      axc_context_set_log_func(ctx_p, lurch_util_axc_log_func);
      axc_context_set_log_level(ctx_p, purple_prefs_get_int(LURCH_PREF_AXC_LOGGING_LEVEL));
  }

  ret_val = axc_init(ctx_p);
  if (ret_val) {
    err_msg_dbg = g_strdup_printf("failed to init axc context");
    goto cleanup;
  }

  if (purple_prefs_get_bool(LURCH_PREF_AXC_LOGGING)) {
    signal_context_set_log_function(axc_context_get_axolotl_ctx(ctx_p), lurch_util_axc_log_func);
  }

  *ctx_pp = ctx_p;

cleanup:
  if (ret_val) {
    axc_context_destroy_all(ctx_p);
  }
  if (err_msg_dbg) {
    purple_debug_error("lurch", "%s: %s (%i)\n", __func__, err_msg_dbg, ret_val);
    g_free(err_msg_dbg);
  }

  g_free (db_fn);
  return ret_val;
}

char * lurch_util_uname_strip(const char * uname) {
  char ** split;
  char * stripped;

  if (!uname || strlen(uname) == 0) {
    return (void *) 0;
  }

  split = g_strsplit(uname, "/", 2);
  stripped = g_strdup(split[0]);

  g_strfreev(split);

  return stripped;
}

char * lurch_util_uname_get_db_fn(const char * uname, const char * which) {
  return g_strconcat(purple_user_dir(), "/", uname, "_", which, LURCH_DB_SUFFIX, NULL);
}

char * lurch_util_fp_get_printable(axc_buf * key_buf_p) {
  gchar * fp = (void *) 0;
  char ** split = (void *) 0;
  const size_t fp_parts_len = 32;
  char * printable = (void *) 0;
  const size_t printable_len = 72;

  if (!key_buf_p) {
    purple_debug_warning("lurch", "%s: Key buffer is null, aborting\n", __func__);
    goto cleanup;
  }

  fp = purple_base16_encode_chunked(axc_buf_get_data(key_buf_p), axc_buf_get_len(key_buf_p));
  if (!fp || strlen(fp) != 98) {
    purple_debug_warning("lurch", "%s: Unexpected fingerprint length, aborting\n", __func__);
    goto cleanup;
  }

  // first part is dismissed for display
  split = g_strsplit(fp, ":", fp_parts_len + 1);
  printable = g_malloc0(printable_len);

  for (int i = 1; i <= fp_parts_len; i++) {
    g_strlcat(printable, split[i], printable_len);

    if (i % 4 == 0 && i != fp_parts_len) {
      g_strlcat(printable, " ", printable_len);
    }
  }

cleanup:
  g_free(fp);
  g_strfreev(split);

  return printable;
}

#define PUBSUB_OWNER_XMLNS PUBSUB_XMLNS "#owner"
#define PUBSUB_ERRORS_XMLNS PUBSUB_XMLNS "#errors"
#define FORM_TYPE_PUBLISH_OPTIONS PUBSUB_XMLNS "#publish-options"
#define FORM_TYPE_NODE_CONFIG PUBSUB_XMLNS "#node_config"

typedef enum {
  LURCH_PEP_PUBLISH_W_OPTIONS,   // first try, the node might be configured differently
  LURCH_PEP_PUBLISH_RECONFIGURED, // with options again, after trying to reconfigure the node
  LURCH_PEP_PUBLISH_WO_OPTIONS   // last resort, e.g. for servers without publish-options
} lurch_pep_publish_stage;

typedef struct {
  xmlnode * publish_node_p;
  lurch_pep_publish_stage stage;
} lurch_pep_publish_state;

static void lurch_util_pep_publish_send(JabberStream * js_p, lurch_pep_publish_state * state_p);

static void lurch_util_pep_publish_state_destroy(lurch_pep_publish_state * state_p) {
  xmlnode_free(state_p->publish_node_p);
  g_free(state_p);
}

/**
 * Creates a submitted data form that sets the 'open' access model, so that contacts without a presence subscription
 * can fetch the item as well, as XEP-0384 requires.
 */
static xmlnode * lurch_util_pep_open_access_form_create(const char * form_type) {
  xmlnode * form_node_p = xmlnode_new("x");
  xmlnode * field_node_p = (void *) 0;

  xmlnode_set_namespace(form_node_p, "jabber:x:data");
  xmlnode_set_attrib(form_node_p, "type", "submit");

  field_node_p = xmlnode_new_child(form_node_p, "field");
  xmlnode_set_attrib(field_node_p, "var", "FORM_TYPE");
  xmlnode_set_attrib(field_node_p, "type", "hidden");
  xmlnode_insert_data(xmlnode_new_child(field_node_p, "value"), form_type, -1);

  field_node_p = xmlnode_new_child(form_node_p, "field");
  xmlnode_set_attrib(field_node_p, "var", "pubsub#access_model");
  xmlnode_insert_data(xmlnode_new_child(field_node_p, "value"), "open", -1);

  return form_node_p;
}

/**
 * Callback for the node configuration IQ. Failing to reconfigure is not final, so the publish is retried either way.
 */
static void lurch_util_pep_configure_cb(JabberStream * js_p, const char * from, JabberIqType type, const char * id,
                                        xmlnode * packet_p, gpointer data_p) {
  lurch_pep_publish_state * state_p = (lurch_pep_publish_state *) data_p;

  (void) from;
  (void) packet_p;

  purple_debug_info("lurch", "%s: configuring node %s %s (%s)\n", __func__,
                    xmlnode_get_attrib(state_p->publish_node_p, "node"),
                    type == JABBER_IQ_RESULT ? "was successful" : "failed", id);

  state_p->stage = LURCH_PEP_PUBLISH_RECONFIGURED;
  lurch_util_pep_publish_send(js_p, state_p);
}

/**
 * Sets the 'open' access model on an existing node, as the publish options are only applied when the node is created.
 */
static void lurch_util_pep_configure_send(JabberStream * js_p, lurch_pep_publish_state * state_p) {
  JabberIq * jiq_p = jabber_iq_new(js_p, JABBER_IQ_SET);
  xmlnode * pubsub_node_p = (void *) 0;
  xmlnode * configure_node_p = (void *) 0;

  pubsub_node_p = xmlnode_new_child(jiq_p->node, PUBSUB_NODE_NAME);
  xmlnode_set_namespace(pubsub_node_p, PUBSUB_OWNER_XMLNS);
  configure_node_p = xmlnode_new_child(pubsub_node_p, "configure");
  xmlnode_set_attrib(configure_node_p, "node", xmlnode_get_attrib(state_p->publish_node_p, "node"));
  xmlnode_insert_child(configure_node_p, lurch_util_pep_open_access_form_create(FORM_TYPE_NODE_CONFIG));

  jabber_iq_set_callback(jiq_p, lurch_util_pep_configure_cb, state_p);
  jabber_iq_send(jiq_p);
}

/**
 * Callback for the IQ sent by lurch_util_pep_publish_send(). Retries if the publish options could not be applied, and
 * logs the final answer.
 */
static void lurch_util_pep_publish_cb(JabberStream * js_p, const char * from, JabberIqType type, const char * id,
                                      xmlnode * packet_p, gpointer data_p) {
  lurch_pep_publish_state * state_p = (lurch_pep_publish_state *) data_p;
  const char * node = xmlnode_get_attrib(state_p->publish_node_p, "node");
  xmlnode * error_node_p = (void *) 0;
  char * packet_str = (void *) 0;

  (void) from;

  if (type != JABBER_IQ_ERROR) {
    purple_debug_info("lurch", "%s: publish %s was successful\n", __func__, id);
    goto cleanup;
  }

  error_node_p = packet_p ? xmlnode_get_child(packet_p, "error") : (void *) 0;

  if (state_p->stage == LURCH_PEP_PUBLISH_W_OPTIONS
      && error_node_p && xmlnode_get_child_with_namespace(error_node_p, "precondition-not-met", PUBSUB_ERRORS_XMLNS)) {
    purple_debug_info("lurch", "%s: node %s is configured differently, reconfiguring it (%s)\n", __func__, node, id);
    lurch_util_pep_configure_send(js_p, state_p);
    return;
  }

  if (state_p->stage != LURCH_PEP_PUBLISH_WO_OPTIONS) {
    purple_debug_info("lurch", "%s: publishing to node %s with the open access model failed, contacts without a presence "
                      "subscription might not be able to fetch it, retrying without publish options (%s)\n", __func__, node, id);
    state_p->stage = LURCH_PEP_PUBLISH_WO_OPTIONS;
    lurch_util_pep_publish_send(js_p, state_p);
    return;
  }

  if (packet_p) {
    packet_str = xmlnode_to_str(packet_p, (void *) 0);
  }
  purple_debug_error("lurch", "%s: publish %s failed: %s\n", __func__, id, packet_str ? packet_str : "(no answer)");

cleanup:
  g_free(packet_str);
  lurch_util_pep_publish_state_destroy(state_p);
}

static void lurch_util_pep_publish_send(JabberStream * js_p, lurch_pep_publish_state * state_p) {
  JabberIq * jiq_p = (void *) 0;
  xmlnode * pubsub_node_p = (void *) 0;

  jiq_p = jabber_iq_new(js_p, JABBER_IQ_SET);

  pubsub_node_p = xmlnode_new_child(jiq_p->node, PUBSUB_NODE_NAME);
  xmlnode_set_namespace(pubsub_node_p, PUBSUB_XMLNS);
  // a copy, as the IQ is freed when it is sent, and a retry needs the node again
  xmlnode_insert_child(pubsub_node_p, xmlnode_copy(state_p->publish_node_p));

  if (state_p->stage != LURCH_PEP_PUBLISH_WO_OPTIONS) {
    xmlnode_insert_child(xmlnode_new_child(pubsub_node_p, "publish-options"),
                         lurch_util_pep_open_access_form_create(FORM_TYPE_PUBLISH_OPTIONS));
  }

  jabber_iq_set_callback(jiq_p, lurch_util_pep_publish_cb, state_p);

  // the IQ is freed when it is sent
  purple_debug_info("lurch", "%s: publishing to node %s (%s)\n", __func__,
                    xmlnode_get_attrib(state_p->publish_node_p, "node"), xmlnode_get_attrib(jiq_p->node, "id"));
  jabber_iq_send(jiq_p);
}

void lurch_util_pep_publish(JabberStream * js_p, xmlnode * publish_node_p) {
  lurch_pep_publish_state * state_p = g_new0(lurch_pep_publish_state, 1);

  state_p->publish_node_p = publish_node_p;
  state_p->stage = LURCH_PEP_PUBLISH_W_OPTIONS;

  lurch_util_pep_publish_send(js_p, state_p);
}
