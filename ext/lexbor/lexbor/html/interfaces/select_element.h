/*
 * Copyright (C) 2018 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#ifndef LEXBOR_HTML_SELECT_ELEMENT_H
#define LEXBOR_HTML_SELECT_ELEMENT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lexbor/html/interface.h"
#include "lexbor/html/interfaces/element.h"


typedef lxb_status_t
(*lxb_html_select_options_cb_f)(lxb_html_select_element_t *el,
                                lxb_html_option_element_t *option, void *ctx);


typedef enum {
    LXB_HTML_SELECT_SELECTEDNESS_UNDEF = 0x00,
    LXB_HTML_SELECT_SELECTEDNESS_NO_ENABLED,
    LXB_HTML_SELECT_SELECTEDNESS_NO_SELECTED,
    LXB_HTML_SELECT_SELECTEDNESS_ONE_SELECTED
}
lxb_html_select_selectedness_t;

struct lxb_html_select_element {
    lxb_html_element_t             element;
    lxb_html_select_selectedness_t selectedness;
};


LXB_API lxb_html_select_element_t *
lxb_html_select_element_interface_create(lxb_html_document_t *document);

LXB_API lxb_html_select_element_t *
lxb_html_select_element_interface_destroy(lxb_html_select_element_t *select_element);

LXB_API lxb_html_selectedcontent_element_t *
lxb_html_select_get_enabled_selectedcontent(lxb_html_select_element_t *el);

LXB_API lxb_status_t
lxb_html_select_list_of_options(lxb_html_select_element_t *el,
                                lxb_html_select_options_cb_f walker_cb, void *ctx);

LXB_API lxb_dom_exception_code_t
lxb_html_select_selectedness_setting_algorithm(lxb_html_select_element_t *el);

LXB_API lxb_dom_exception_code_t
lxb_html_select_selectedness_update(lxb_html_select_element_t *el);

LXB_API lxb_dom_exception_code_t
lxb_html_select_option_inserted(lxb_html_select_element_t *el,
                                lxb_html_option_element_t *option);

LXB_API lxb_dom_exception_code_t
lxb_html_select_option_unselected(lxb_html_select_element_t *el);

LXB_API void
lxb_html_select_descendants_removed(lxb_dom_node_t *removed_node,
                                    lxb_dom_node_t *old_parent);

LXB_API lxb_status_t
lxb_html_select_element_insert_steps(lxb_dom_node_t *inserted_node);

LXB_API lxb_status_t
lxb_html_select_element_pop_open_elements(lxb_dom_node_t *node);

LXB_API lxb_status_t
lxb_html_select_attr_steps_append(lxb_dom_element_t *element,
                                  lxb_dom_attr_id_t name,
                                  const lxb_char_t *old_value, size_t old_len,
                                  const lxb_char_t *value, size_t value_len,
                                  lxb_ns_id_t ns);

LXB_API lxb_status_t
lxb_html_select_attr_steps_change(lxb_dom_element_t *element,
                                  lxb_dom_attr_id_t name,
                                  const lxb_char_t *old_value, size_t old_len,
                                  const lxb_char_t *value, size_t value_len,
                                  lxb_ns_id_t ns);

LXB_API lxb_status_t
lxb_html_select_attr_steps_remove(lxb_dom_element_t *element,
                                  lxb_dom_attr_id_t name,
                                  const lxb_char_t *old_value, size_t old_len,
                                  const lxb_char_t *value, size_t value_len,
                                  lxb_ns_id_t ns);


#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LEXBOR_HTML_SELECT_ELEMENT_H */
