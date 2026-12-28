/*
 * Copyright (C) 2018 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#ifndef LEXBOR_HTML_OPT_GROUP_ELEMENT_H
#define LEXBOR_HTML_OPT_GROUP_ELEMENT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lexbor/html/interface.h"
#include "lexbor/html/interfaces/element.h"


struct lxb_html_opt_group_element {
    lxb_html_element_t element;
};


LXB_API lxb_html_opt_group_element_t *
lxb_html_opt_group_element_interface_create(lxb_html_document_t *document);

LXB_API lxb_html_opt_group_element_t *
lxb_html_opt_group_element_interface_destroy(lxb_html_opt_group_element_t *opt_group_element);

LXB_API lxb_status_t
lxb_html_opt_group_attr_steps_change(lxb_dom_element_t *element,
                                     lxb_dom_attr_id_t name,
                                     const lxb_char_t *old_value, size_t old_len,
                                     const lxb_char_t *value, size_t value_len,
                                     lxb_ns_id_t ns);


#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LEXBOR_HTML_OPT_GROUP_ELEMENT_H */
