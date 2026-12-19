#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>
#include <glib.h>

#include "axc.h"

#include "../src/lurch.h"
#include "../src/lurch_util.h"

void __wrap_purple_debug_error(const char * category, const char * format, ...) {
    function_called();
}

void __wrap_purple_debug_info(const char * category, const char * format, ...) {
    function_called();
}

void __wrap_purple_debug_misc(const char * category, const char * format, ...) {
}

int __wrap_axc_context_create(axc_context ** axc_ctx_pp) {
    int ret_val;
    ret_val = mock_type(int);
    return ret_val;
}

const char * __wrap_purple_user_dir(void) {
    char * user_dir;
    user_dir = mock_ptr_type(char *);
    return user_dir;
}

gboolean __wrap_purple_prefs_get_bool(const char * pref_name) {
    check_expected(pref_name);

    gboolean pref_val;
    pref_val = mock_type(gboolean);
    return pref_val;
}

int __wrap_purple_prefs_get_int(const char * pref_name) {
    check_expected(pref_name);

    int pref_val;
    pref_val = mock_type(int);
    return pref_val;
}

/**
 * Returns the value of the pubsub#access_model field of a data form, or "" if there is no form or field.
 * g_free() when done.
 */
static char * form_access_model(xmlnode * form_node_p) {
    if (!form_node_p) {
        return g_strdup("");
    }
    for (xmlnode * field_node_p = xmlnode_get_child(form_node_p, "field"); field_node_p; field_node_p = xmlnode_get_next_twin(field_node_p)) {
        if (!g_strcmp0(xmlnode_get_attrib(field_node_p, "var"), "pubsub#access_model")) {
            return xmlnode_get_data(xmlnode_get_child(field_node_p, "value"));
        }
    }
    return g_strdup("");
}

/**
 * The mock asserts the function was called and checks the IQ's type. It handles two kinds of IQs:
 * A publish, checking via 'action' that it is "publish", via 'node' the publish node's name, via 'item_id' its item's
 * ID, and via 'access_model' the access model in the publish options, or "" without any.
 * A node configuration, checking via 'action' that it is "configure", via 'node' the node's name, via 'item_id' that it
 * is "", and via 'access_model' the access model that is set.
 * Then it calls the IQ's callback with a mocked answer type and packet.
 */
void __wrap_jabber_iq_send(JabberIq * iq_p) {
    function_called();

    assert_int_equal(iq_p->type, JABBER_IQ_SET);

    const char * action = (void *) 0;
    const char * node = (void *) 0;
    const char * item_id = "";
    xmlnode * form_node_p = (void *) 0;

    xmlnode * pubsub_node_p = xmlnode_get_child_with_namespace(iq_p->node, "pubsub", "http://jabber.org/protocol/pubsub");
    if (pubsub_node_p) {
        action = "publish";
        xmlnode * publish_node_p = xmlnode_get_child(pubsub_node_p, "publish");
        node = xmlnode_get_attrib(publish_node_p, "node");
        item_id = xmlnode_get_attrib(xmlnode_get_child(publish_node_p, "item"), "id");
        xmlnode * options_node_p = xmlnode_get_child(pubsub_node_p, "publish-options");
        form_node_p = options_node_p ? xmlnode_get_child_with_namespace(options_node_p, "x", "jabber:x:data") : (void *) 0;
    } else {
        pubsub_node_p = xmlnode_get_child_with_namespace(iq_p->node, "pubsub", "http://jabber.org/protocol/pubsub#owner");
        assert_non_null(pubsub_node_p);
        action = "configure";
        xmlnode * configure_node_p = xmlnode_get_child(pubsub_node_p, "configure");
        node = xmlnode_get_attrib(configure_node_p, "node");
        form_node_p = xmlnode_get_child_with_namespace(configure_node_p, "x", "jabber:x:data");
    }

    char * access_model = form_access_model(form_node_p);
    check_expected(action);
    check_expected(node);
    check_expected(item_id);
    check_expected(access_model);
    g_free(access_model);

    assert_non_null(iq_p->callback);
    JabberIqType answer_type = mock_type(JabberIqType);
    xmlnode * answer_p = mock_ptr_type(xmlnode *);
    iq_p->callback(iq_p->js, (void *) 0, answer_type, iq_p->id, answer_p, iq_p->callback_data);

    jabber_iq_free(iq_p);
}

/**
 * Sets up the expectations for one IQ sent via the __wrap_jabber_iq_send() mock and the answer it gets.
 */
static void expect_iq(const char * action, const char * node, const char * item_id, const char * access_model,
                      JabberIqType answer_type, xmlnode * answer_p) {
    expect_function_call(__wrap_jabber_iq_send);
    expect_string(__wrap_jabber_iq_send, action, action);
    expect_string(__wrap_jabber_iq_send, node, node);
    expect_string(__wrap_jabber_iq_send, item_id, item_id);
    expect_string(__wrap_jabber_iq_send, access_model, access_model);
    will_return(__wrap_jabber_iq_send, answer_type);
    will_return(__wrap_jabber_iq_send, answer_p);
}

char * __wrap_purple_base16_encode_chunked(const guchar *data, gsize len) {
    char * fp;
    fp = mock_ptr_type(char *);
    return fp;
}

/**
 * Log only errors when log level is set to AXC_LOG_ERROR, using purple_debug_error().
 */
static void test_lurch_util_axc_log_func_error(void ** state) {
    (void) state;

    axc_context * axc_ctx_p = (void *) 0;

    (void) axc_context_create(&axc_ctx_p);
    axc_context_set_log_level(axc_ctx_p, AXC_LOG_ERROR);
    expect_function_call(__wrap_purple_debug_error);

    lurch_util_axc_log_func(AXC_LOG_ERROR, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_WARNING, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_NOTICE, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_INFO, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_DEBUG, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(-1, "test", 4, axc_ctx_p);

    axc_context_destroy_all(axc_ctx_p);
}

/**
 * Log level info and above, but not below.
 */
static void test_lurch_util_axc_log_func_info(void ** state) {
    (void) state;

    axc_context * axc_ctx_p = (void *) 0;

    (void) axc_context_create(&axc_ctx_p);
    axc_context_set_log_level(axc_ctx_p, AXC_LOG_INFO);
    expect_function_call(__wrap_purple_debug_error);
    expect_function_calls(__wrap_purple_debug_info, 2);

    lurch_util_axc_log_func(AXC_LOG_ERROR, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_WARNING, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_NOTICE, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_INFO, "test", 4, axc_ctx_p);
    lurch_util_axc_log_func(AXC_LOG_DEBUG, "test", 4, axc_ctx_p);

    axc_context_destroy_all(axc_ctx_p);
}


static void test_lurch_util_axc_get_init_ctx_w_logging(void ** state) {
    (void) state;

    will_return(__wrap_purple_user_dir, "/home/testuser/.purple");

    expect_string_count(__wrap_purple_prefs_get_bool, pref_name, LURCH_PREF_AXC_LOGGING, 2);
    will_return_count(__wrap_purple_prefs_get_bool, TRUE, 2);

    expect_string(__wrap_purple_prefs_get_int, pref_name, LURCH_PREF_AXC_LOGGING_LEVEL);
    will_return(__wrap_purple_prefs_get_int, AXC_LOG_NOTICE);

    char * test_jid = "test-user@example.com";

    axc_context * test_axc_ctx_p = (void *) 0;
    lurch_util_axc_get_init_ctx(test_jid, &test_axc_ctx_p);

    assert_string_equal(axc_context_get_db_fn(test_axc_ctx_p), "/home/testuser/.purple/test-user@example.com_axc_db.sqlite");
    assert_int_equal(axc_context_get_log_level(test_axc_ctx_p), AXC_LOG_NOTICE);
}

static void test_lurch_util_axc_get_init_ctx_wo_logging(void ** state) {
    (void) state;

    will_return(__wrap_purple_user_dir, "/home/testuser/.purple");

    expect_string_count(__wrap_purple_prefs_get_bool, pref_name, LURCH_PREF_AXC_LOGGING, 2);
    will_return_count(__wrap_purple_prefs_get_bool, FALSE, 2);

    char * test_jid = "test-user@example.com";

    axc_context * test_axc_ctx_p = (void *) 0;
    lurch_util_axc_get_init_ctx(test_jid, &test_axc_ctx_p);

    assert_string_equal(axc_context_get_db_fn(test_axc_ctx_p), "/home/testuser/.purple/test-user@example.com_axc_db.sqlite");
    assert_int_equal(axc_context_get_log_level(test_axc_ctx_p), -1);
}

static void test_lurch_util_uname_strip(void ** state) {
    (void) state;

    assert_string_equal(lurch_util_uname_strip("node@domain/resource"), "node@domain");
}

static void test_lurch_util_uname_strip_no_resource(void ** state) {
    (void) state;

    assert_string_equal(lurch_util_uname_strip("node@domain/"), "node@domain");
    assert_string_equal(lurch_util_uname_strip("node@domain"), "node@domain");
}

static void test_lurch_util_uname_strip_empty(void ** state) {
    (void) state;

    assert_null(lurch_util_uname_strip(""));
    assert_null(lurch_util_uname_strip(NULL));
}

static void test_lurch_util_uname_get_db_fn(void ** state) {
    (void) state;

    will_return(__wrap_purple_user_dir, "/home/testuser/.purple");

    assert_string_equal(lurch_util_uname_get_db_fn("test-uname@example.com", "TESTTYPE"),
    "/home/testuser/.purple/test-uname@example.com_TESTTYPE_db.sqlite");
}

static void test_lurch_util_fp_get_printable(void ** state) {
    (void) state;

    const char * fp_as_returned_by_pidgin =
        "12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:ab:cd:ef:gh";

    will_return(__wrap_purple_base16_encode_chunked, g_strdup(fp_as_returned_by_pidgin));

    char * printable_fp = lurch_util_fp_get_printable((void *) &"fake non-null pointer");
    assert_non_null(printable_fp);
    assert_string_equal(printable_fp, "34567812 34567812 34567812 34567812 34567812 34567812 34567812 abcdefgh");
}

static void test_lurch_util_fp_get_printable_invalid(void ** state) {
    (void) state;

    assert_null(lurch_util_fp_get_printable(NULL));

    will_return(__wrap_purple_base16_encode_chunked, NULL);
    assert_null(lurch_util_fp_get_printable((void *) &"fake non-null pointer"));

    const char * too_short =
        "12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:ab:cd:efgh";
    will_return(__wrap_purple_base16_encode_chunked, g_strdup(too_short));
    assert_null(lurch_util_fp_get_printable((void *) &"fake non-null pointer"));

    const char * too_long =
        "12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:34:56:78:12:ab:cd:ef:gh:";
    will_return(__wrap_purple_base16_encode_chunked, g_strdup(too_long));

    assert_null(lurch_util_fp_get_printable((void *) &"fake non-null pointer"));
}

#define DL_NODE "eu.siacs.conversations.axolotl.devicelist"
#define BUNDLE_NODE "eu.siacs.conversations.axolotl.bundles:4223"

/**
 * Sends the PEP item in a pubsub IQ of type set, asking for the open access model, and logs the server's success
 * answer as info.
 */
static void test_lurch_util_pep_publish_result(void ** state) {
    (void) state;

    JabberStream fake_js = {.next_id = 1}; // needed so an iq can be created
    xmlnode * publish_node_p = xmlnode_from_str(
        "<publish node='" DL_NODE "'>"
          "<item id='current'><list xmlns='eu.siacs.conversations.axolotl'><device id='4223'/></list></item>"
        "</publish>", -1);

    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", DL_NODE, "current", "open", JABBER_IQ_RESULT, NULL);
    expect_function_call(__wrap_purple_debug_info);

    lurch_util_pep_publish(&fake_js, publish_node_p);
}

/**
 * Retries without publish options if publishing with them fails, e.g. because the server does not support them, and
 * logs an error in case the server answers that with an error as well.
 */
static void test_lurch_util_pep_publish_error(void ** state) {
    (void) state;

    JabberStream fake_js = {.next_id = 1}; // needed so an iq can be created
    xmlnode * publish_node_p = xmlnode_from_str(
        "<publish node='" BUNDLE_NODE "'>"
          "<item id='current'><bundle xmlns='eu.siacs.conversations.axolotl'/></item>"
        "</publish>", -1);
    xmlnode * error_iq_p = xmlnode_from_str(
        "<iq type='error'><error type='cancel'>"
          "<forbidden xmlns='urn:ietf:params:xml:ns:xmpp-stanzas'/>"
        "</error></iq>", -1);

    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", BUNDLE_NODE, "current", "open", JABBER_IQ_ERROR, error_iq_p);
    expect_function_call(__wrap_purple_debug_info);
    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", BUNDLE_NODE, "current", "", JABBER_IQ_ERROR, error_iq_p);
    expect_function_call(__wrap_purple_debug_error);

    lurch_util_pep_publish(&fake_js, publish_node_p);

    xmlnode_free(error_iq_p);
}

/**
 * Retries without publish options in case the server does not answer, and logs success if that works.
 */
static void test_lurch_util_pep_publish_wo_options(void ** state) {
    (void) state;

    JabberStream fake_js = {.next_id = 1}; // needed so an iq can be created
    xmlnode * publish_node_p = xmlnode_from_str(
        "<publish node='" BUNDLE_NODE "'>"
          "<item id='current'><bundle xmlns='eu.siacs.conversations.axolotl'/></item>"
        "</publish>", -1);

    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", BUNDLE_NODE, "current", "open", JABBER_IQ_ERROR, NULL);
    expect_function_call(__wrap_purple_debug_info);
    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", BUNDLE_NODE, "current", "", JABBER_IQ_RESULT, NULL);
    expect_function_call(__wrap_purple_debug_info);

    lurch_util_pep_publish(&fake_js, publish_node_p);
}

/**
 * Reconfigures a node that already exists with another access model, then publishes with the options again.
 */
static void test_lurch_util_pep_publish_reconfigure(void ** state) {
    (void) state;

    JabberStream fake_js = {.next_id = 1}; // needed so an iq can be created
    xmlnode * publish_node_p = xmlnode_from_str(
        "<publish node='" DL_NODE "'>"
          "<item id='current'><list xmlns='eu.siacs.conversations.axolotl'><device id='4223'/></list></item>"
        "</publish>", -1);
    xmlnode * error_iq_p = xmlnode_from_str(
        "<iq type='error'><error type='cancel'>"
          "<conflict xmlns='urn:ietf:params:xml:ns:xmpp-stanzas'/>"
          "<precondition-not-met xmlns='http://jabber.org/protocol/pubsub#errors'/>"
        "</error></iq>", -1);

    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", DL_NODE, "current", "open", JABBER_IQ_ERROR, error_iq_p);
    expect_function_call(__wrap_purple_debug_info);
    expect_iq("configure", DL_NODE, "", "open", JABBER_IQ_RESULT, NULL);
    expect_function_call(__wrap_purple_debug_info);
    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", DL_NODE, "current", "open", JABBER_IQ_RESULT, NULL);
    expect_function_call(__wrap_purple_debug_info);

    lurch_util_pep_publish(&fake_js, publish_node_p);

    xmlnode_free(error_iq_p);
}

/**
 * Does not try to reconfigure the node a second time if the precondition is still not met afterwards, but publishes
 * without options.
 */
static void test_lurch_util_pep_publish_reconfigure_failed(void ** state) {
    (void) state;

    JabberStream fake_js = {.next_id = 1}; // needed so an iq can be created
    xmlnode * publish_node_p = xmlnode_from_str(
        "<publish node='" DL_NODE "'>"
          "<item id='current'><list xmlns='eu.siacs.conversations.axolotl'><device id='4223'/></list></item>"
        "</publish>", -1);
    xmlnode * error_iq_p = xmlnode_from_str(
        "<iq type='error'><error type='cancel'>"
          "<conflict xmlns='urn:ietf:params:xml:ns:xmpp-stanzas'/>"
          "<precondition-not-met xmlns='http://jabber.org/protocol/pubsub#errors'/>"
        "</error></iq>", -1);

    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", DL_NODE, "current", "open", JABBER_IQ_ERROR, error_iq_p);
    expect_function_call(__wrap_purple_debug_info);
    expect_iq("configure", DL_NODE, "", "open", JABBER_IQ_ERROR, NULL);
    expect_function_call(__wrap_purple_debug_info);
    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", DL_NODE, "current", "open", JABBER_IQ_ERROR, error_iq_p);
    expect_function_call(__wrap_purple_debug_info);
    expect_function_call(__wrap_purple_debug_info);
    expect_iq("publish", DL_NODE, "current", "", JABBER_IQ_RESULT, NULL);
    expect_function_call(__wrap_purple_debug_info);

    lurch_util_pep_publish(&fake_js, publish_node_p);

    xmlnode_free(error_iq_p);
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_lurch_util_axc_log_func_error),
        cmocka_unit_test(test_lurch_util_axc_log_func_info),
        cmocka_unit_test(test_lurch_util_axc_get_init_ctx_w_logging),
        cmocka_unit_test(test_lurch_util_axc_get_init_ctx_wo_logging),
        cmocka_unit_test(test_lurch_util_uname_strip),
        cmocka_unit_test(test_lurch_util_uname_strip_no_resource),
        cmocka_unit_test(test_lurch_util_uname_strip_empty),
        cmocka_unit_test(test_lurch_util_uname_get_db_fn),
        cmocka_unit_test(test_lurch_util_fp_get_printable),
        cmocka_unit_test(test_lurch_util_fp_get_printable_invalid),
        cmocka_unit_test(test_lurch_util_pep_publish_result),
        cmocka_unit_test(test_lurch_util_pep_publish_error),
        cmocka_unit_test(test_lurch_util_pep_publish_wo_options),
        cmocka_unit_test(test_lurch_util_pep_publish_reconfigure),
        cmocka_unit_test(test_lurch_util_pep_publish_reconfigure_failed)
    };

    return cmocka_run_group_tests_name("lurch_util", tests, NULL, NULL);
}