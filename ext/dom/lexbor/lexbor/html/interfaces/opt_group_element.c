/*
 * Copyright (C) 2018 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/html/interfaces/opt_group_element.h"
#include "lexbor/html/interfaces/option_element.h"
#include "lexbor/html/interfaces/select_element.h"
#include "lexbor/html/interfaces/document.h"


lxb_html_opt_group_element_t *
lxb_html_opt_group_element_interface_create(lxb_html_document_t *document)
{
    lxb_html_opt_group_element_t *element;

    element = lexbor_mraw_calloc(document->dom_document.mraw,
                                 sizeof(lxb_html_opt_group_element_t));
    if (element == NULL) {
        return NULL;
    }

    lxb_dom_node_t *node = lxb_dom_interface_node(element);

    node->owner_document = lxb_html_document_original_ref(document);
    node->type = LXB_DOM_NODE_TYPE_ELEMENT;

    return element;
}

lxb_html_opt_group_element_t *
lxb_html_opt_group_element_interface_destroy(lxb_html_opt_group_element_t *opt_group_element)
{
    (void) lxb_dom_node_interface_destroy(lxb_dom_interface_node(opt_group_element));
    return NULL;
}

lxb_status_t
lxb_html_opt_group_attr_steps_change(lxb_dom_element_t *element,
                                     lxb_dom_attr_id_t name,
                                     const lxb_char_t *old_value, size_t old_len,
                                     const lxb_char_t *value, size_t value_len,
                                     lxb_ns_id_t ns)
{
    lxb_dom_node_t *node;
    lxb_html_select_element_t *select;

    if (name != LXB_DOM_ATTR_DISABLED) {
        return LXB_STATUS_OK;
    }

    node = lxb_dom_interface_node(element);

    select = lxb_html_option_element_ancestor_select(node->parent);
    if (select != NULL) {
        (void) lxb_html_select_selectedness_update(select);
    }

    return LXB_STATUS_OK;
}
