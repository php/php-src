/*
 * Copyright (C) 2018-2026 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/html/interfaces/select_element.h"
#include "lexbor/html/interfaces/option_element.h"
#include "lexbor/html/interfaces/document.h"
#include "lexbor/html/interfaces/selectedcontent_element.h"
#include "lexbor/html/common.h"
#include "lexbor/dom/exception.h"


typedef struct {
    lxb_html_option_element_t *first;
    lxb_html_option_element_t *last;
    size_t                    selected;
}
lxb_html_select_selectedness_ctx_t;


static lxb_dom_exception_code_t
lxb_html_select_selectedness_set(lxb_html_select_element_t *el,
                                 lxb_html_option_element_t **selected);
static lxb_status_t
lxb_html_select_selectedness_one_cb(lxb_html_select_element_t *el,
                                    lxb_html_option_element_t *option, void *ctx);
static lxb_status_t
lxb_html_select_selectedness_two_cb(lxb_html_select_element_t *el,
                                    lxb_html_option_element_t *option, void *ctx);
static lxb_status_t
lxb_html_select_first_enabled_cb(lxb_html_select_element_t *el,
                                 lxb_html_option_element_t *option, void *ctx);
static lxb_status_t
lxb_html_select_removed_cb(lxb_html_select_element_t *el,
                           lxb_html_option_element_t *option, void *ctx);
static lxb_status_t
lxb_html_select_first_selected_cb(lxb_html_select_element_t *el,
                                  lxb_html_option_element_t *option, void *ctx);
static lexbor_action_t
lxb_html_select_find_selectedcontent_cb(lxb_dom_node_t *node, void *ctx);
static lxb_status_t
lxb_html_select_options_walk(lxb_html_select_element_t *el,
                             lxb_dom_node_t *root, bool in_optgroup,
                             lxb_html_select_options_cb_f walker_cb, void *ctx);


lxb_html_select_element_t *
lxb_html_select_element_interface_create(lxb_html_document_t *document)
{
    lxb_html_select_element_t *element;

    element = lexbor_mraw_calloc(document->dom_document.mraw,
                                 sizeof(lxb_html_select_element_t));
    if (element == NULL) {
        return NULL;
    }

    lxb_dom_node_t *node = lxb_dom_interface_node(element);

    node->owner_document = lxb_html_document_original_ref(document);
    node->type = LXB_DOM_NODE_TYPE_ELEMENT;

    return element;
}

lxb_html_select_element_t *
lxb_html_select_element_interface_destroy(lxb_html_select_element_t *select_element)
{
    (void) lxb_dom_node_interface_destroy(lxb_dom_interface_node(select_element));
    return NULL;
}

size_t
lxb_html_select_selectedness_display_size(lxb_html_select_element_t *el)
{
    int64_t len;
    lexbor_str_t *value;
    lxb_status_t status;
    lxb_dom_attr_t *size, *multiple;

    size = lxb_dom_element_attr_by_id(lxb_dom_interface_element(el),
                                      LXB_DOM_ATTR_SIZE);
    if (size == NULL) {
        goto default_size;
    }

    value = size->value;

    if (value == NULL) {
        goto default_size;
    }

    status = lxb_html_common_parsing_nonneg_integer(value->data, value->length,
                                                    &len);
    if (status != LXB_STATUS_OK || len < 0) {
        goto default_size;
    }

    if ((uint64_t) len > SIZE_MAX) {
        return SIZE_MAX;
    }

    return (size_t) len;

default_size:

    multiple = lxb_dom_element_attr_by_id(lxb_dom_interface_element(el),
                                          LXB_DOM_ATTR_MULTIPLE);
    if (multiple == NULL) {
        return 1;
    }

    return 4;
}

lxb_dom_exception_code_t
lxb_html_select_selectedness_setting_algorithm(lxb_html_select_element_t *el)
{
    lxb_html_option_element_t *selected;

    return lxb_html_select_selectedness_set(el, &selected);
}

static lxb_dom_exception_code_t
lxb_html_select_selectedness_set(lxb_html_select_element_t *el,
                                 lxb_html_option_element_t **selected)
{
    lxb_status_t status;
    size_t display_size;
    lxb_dom_attr_t *multiple;
    lxb_html_select_selectedness_ctx_t snctx;

    *selected = NULL;
    el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_UNDEF;

    multiple = lxb_dom_element_attr_by_id(lxb_dom_interface_element(el),
                                           LXB_DOM_ATTR_MULTIPLE);
    if (multiple != NULL) {
        return LXB_DOM_EXCEPTION_OK;
    }

    /*
     * Step 1. If the element's multiple attribute is absent, and the element's
     * display size is 1, and no option elements in the element's list of
     * options have their selectedness set to true, then set the selectedness
     * of the first option element in the list of options in tree order that is
     * not disabled, if any, to true and return.
     */

    snctx.first = NULL;
    snctx.last = NULL;
    snctx.selected = 0;

    status = lxb_html_select_list_of_options(el,
                                             lxb_html_select_selectedness_one_cb,
                                             &snctx);
    if (status != LXB_STATUS_OK) {
        return LXB_DOM_EXCEPTION_ERR;
    }

    if (snctx.selected == 0) {
        if (snctx.first == NULL) {
            el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_NO_ENABLED;
            return LXB_DOM_EXCEPTION_OK;
        }

        display_size = lxb_html_select_selectedness_display_size(el);

        if (display_size != 1) {
            el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_NO_SELECTED;
            return LXB_DOM_EXCEPTION_OK;
        }

        snctx.first->selectedness = true;
        snctx.last = snctx.first;
    }

    /*
     * Step 2. If the element's multiple attribute is absent, and two or more
     * option elements in the element's list of options have their selectedness
     * set to true, then set the selectedness of all but the last option element
     * with its selectedness set to true in the list of options in tree order
     * to false.
     */

    if (snctx.selected >= 2) {
        status = lxb_html_select_list_of_options(el,
                                                 lxb_html_select_selectedness_two_cb,
                                                 &snctx);
        if (status != LXB_STATUS_OK) {
            return LXB_DOM_EXCEPTION_ERR;
        }
    }

    *selected = snctx.last;
    el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_ONE_SELECTED;

    return LXB_DOM_EXCEPTION_OK;
}

lxb_inline bool
lxb_html_select_in_optgroup(lxb_dom_node_t *node, lxb_dom_node_t *root)
{
    while (node != root) {
        if (node->local_name == LXB_TAG_OPTGROUP && node->ns == LXB_NS_HTML) {
            return true;
        }

        node = node->parent;
    }

    return false;
}

static bool
lxb_html_select_unselect_before(lxb_html_select_element_t *el,
                                lxb_dom_node_t *node)
{
    lxb_html_option_element_t *option;
    lxb_dom_node_t *root = lxb_dom_interface_node(el);

    for (;;) {
        if (node->prev != NULL) {
            node = node->prev;

            while (node->last_child != NULL) {
                node = node->last_child;
            }
        }
        else {
            node = node->parent;

            if (node == root) {
                return false;
            }
        }

        if (node->local_name != LXB_TAG_OPTION || node->ns != LXB_NS_HTML) {
            continue;
        }

        option = lxb_html_interface_option(node);

        if (option->selectedness
            && lxb_html_option_element_ancestor_select(node->parent) == el)
        {
            option->selectedness = false;
            return true;
        }
    }
}

lxb_dom_exception_code_t
lxb_html_select_selectedness_update(lxb_html_select_element_t *el)
{
    switch (el->selectedness) {
        case LXB_HTML_SELECT_SELECTEDNESS_ONE_SELECTED:
            return LXB_DOM_EXCEPTION_OK;

        case LXB_HTML_SELECT_SELECTEDNESS_NO_SELECTED:
            if (lxb_html_select_selectedness_display_size(el) != 1) {
                return LXB_DOM_EXCEPTION_OK;
            }

            break;

        default:
            break;
    }

    return lxb_html_select_selectedness_setting_algorithm(el);
}

lxb_dom_exception_code_t
lxb_html_select_option_inserted(lxb_html_select_element_t *el,
                                lxb_html_option_element_t *option)
{
    lxb_dom_node_t *node = lxb_dom_interface_node(option);

    switch (el->selectedness) {
        case LXB_HTML_SELECT_SELECTEDNESS_ONE_SELECTED:
            if (!option->selectedness) {
                return LXB_DOM_EXCEPTION_OK;
            }

            if (lxb_html_select_unselect_before(el, node)) {
                return LXB_DOM_EXCEPTION_OK;
            }

            break;

        case LXB_HTML_SELECT_SELECTEDNESS_NO_SELECTED:
            if (option->selectedness) {
                el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_ONE_SELECTED;
            }

            return LXB_DOM_EXCEPTION_OK;

        case LXB_HTML_SELECT_SELECTEDNESS_NO_ENABLED:
            if (option->selectedness) {
                el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_ONE_SELECTED;
                return LXB_DOM_EXCEPTION_OK;
            }

            if (lxb_html_option_is_disabled(option)) {
                return LXB_DOM_EXCEPTION_OK;
            }

            break;

        default:
            break;
    }

    return lxb_html_select_selectedness_setting_algorithm(el);
}

lxb_dom_exception_code_t
lxb_html_select_option_unselected(lxb_html_select_element_t *el)
{
    lxb_html_option_element_t *first = NULL;

    if (el->selectedness != LXB_HTML_SELECT_SELECTEDNESS_ONE_SELECTED) {
        return lxb_html_select_selectedness_setting_algorithm(el);
    }

    if (lxb_html_select_selectedness_display_size(el) != 1) {
        el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_NO_SELECTED;
        return LXB_DOM_EXCEPTION_OK;
    }

    (void) lxb_html_select_list_of_options(el, lxb_html_select_first_enabled_cb,
                                           &first);
    if (first == NULL) {
        el->selectedness = LXB_HTML_SELECT_SELECTEDNESS_NO_ENABLED;
        return LXB_DOM_EXCEPTION_OK;
    }

    first->selectedness = true;

    return LXB_DOM_EXCEPTION_OK;
}

static lxb_status_t
lxb_html_select_first_enabled_cb(lxb_html_select_element_t *el,
                                 lxb_html_option_element_t *option, void *ctx)
{
    lxb_html_option_element_t **first = ctx;

    if (lxb_html_option_is_disabled(option)) {
        return LXB_STATUS_OK;
    }

    *first = option;

    return LXB_STATUS_STOP;
}

void
lxb_html_select_descendants_removed(lxb_dom_node_t *removed_node,
                                    lxb_dom_node_t *old_parent)
{
    bool in_optgroup, selected;
    lxb_html_select_element_t *el;

    el = lxb_html_option_element_ancestor_select(old_parent);
    if (el == NULL) {
        return;
    }

    in_optgroup = lxb_html_select_in_optgroup(old_parent,
                                              lxb_dom_interface_node(el));

    if (removed_node->ns == LXB_NS_HTML) {
        switch (removed_node->local_name) {
            case LXB_TAG_SELECT:
            case LXB_TAG_DATALIST:
            case LXB_TAG_HR:
            case LXB_TAG_OPTION:
            case LXB_TAG_SELECTEDCONTENT:
                return;

            case LXB_TAG_OPTGROUP:
                if (in_optgroup) {
                    return;
                }

                in_optgroup = true;
                break;

            default:
                break;
        }
    }

    selected = false;

    (void) lxb_html_select_options_walk(el, removed_node, in_optgroup,
                                        lxb_html_select_removed_cb, &selected);
    if (selected) {
        (void) lxb_html_select_option_unselected(el);
    }
}

static lxb_status_t
lxb_html_select_removed_cb(lxb_html_select_element_t *el,
                           lxb_html_option_element_t *option, void *ctx)
{
    bool *selected = ctx;

    *selected = option->selectedness;

    return (option->selectedness) ? LXB_STATUS_STOP : LXB_STATUS_OK;
}

static lxb_status_t
lxb_html_select_selectedness_one_cb(lxb_html_select_element_t *el,
                                    lxb_html_option_element_t *option, void *ctx)
{
    lxb_html_select_selectedness_ctx_t *snctx = ctx;

    if (option->selectedness) {
        snctx->selected += 1;
        snctx->last = option;
    }

    if (snctx->first == NULL
        && !lxb_html_option_is_disabled(option))
    {
        snctx->first = option;
    }

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_html_select_selectedness_two_cb(lxb_html_select_element_t *el,
                                    lxb_html_option_element_t *option, void *ctx)
{
    lxb_html_select_selectedness_ctx_t *snctx = ctx;

    if (option->selectedness && option != snctx->last) {
        option->selectedness = false;
    }

    return LXB_STATUS_OK;
}

lxb_html_selectedcontent_element_t *
lxb_html_select_get_enabled_selectedcontent(lxb_html_select_element_t *el)
{
    lxb_dom_attr_t *multiple;
    lxb_dom_node_t *selectedcontent, *node;

    multiple = lxb_dom_element_attr_by_id(lxb_dom_interface_element(el),
                                          LXB_DOM_ATTR_MULTIPLE);
    if (multiple != NULL) {
        return NULL;
    }

    selectedcontent = NULL;
    node = lxb_dom_interface_node(el);

    lxb_dom_node_simple_walk(node, lxb_html_select_find_selectedcontent_cb,
                             &selectedcontent);
    if (selectedcontent == NULL) {
        return NULL;
    }

    node = node->parent;

    while (node != NULL) {
        if (node->ns == LXB_NS_HTML) {
            switch (node->local_name) {
                case LXB_TAG_SELECT:
                case LXB_TAG_OPTION:
                case LXB_TAG_SELECTEDCONTENT:
                    return NULL;

                default:
                    break;
            }
        }

        node = node->parent;
    }

    return lxb_html_interface_selectedcontent(selectedcontent);
}

static lexbor_action_t
lxb_html_select_find_selectedcontent_cb(lxb_dom_node_t *node, void *ctx)
{
    lxb_dom_node_t **selectedcontent;

    if (node->ns != LXB_NS_HTML) {
        return LEXBOR_ACTION_OK;
    }

    switch (node->local_name) {
        case LXB_TAG_SELECTEDCONTENT:
            selectedcontent = ctx;
            *selectedcontent = node;

            return LEXBOR_ACTION_STOP;

        case LXB_TAG_SELECT:
        case LXB_TAG_OPTION:
            return LEXBOR_ACTION_NEXT;

        default:
            return LEXBOR_ACTION_OK;
    }
}

lxb_status_t
lxb_html_select_element_insert_steps(lxb_dom_node_t *inserted_node)
{
    lxb_html_select_element_t *select = lxb_html_interface_select(inserted_node);

    (void) lxb_html_select_selectedness_setting_algorithm(select);

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_html_select_attr_steps_append(lxb_dom_element_t *element,
                                  lxb_dom_attr_id_t name,
                                  const lxb_char_t *old_value, size_t old_len,
                                  const lxb_char_t *value, size_t value_len,
                                  lxb_ns_id_t ns)
{
    lxb_html_select_element_t *select = lxb_html_interface_select(element);

    if (name == LXB_DOM_ATTR_SIZE) {
        (void) lxb_html_select_selectedness_update(select);
    }
    else if (name == LXB_DOM_ATTR_MULTIPLE) {
        (void) lxb_html_select_selectedness_setting_algorithm(select);
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_html_select_attr_steps_change(lxb_dom_element_t *element,
                                  lxb_dom_attr_id_t name,
                                  const lxb_char_t *old_value, size_t old_len,
                                  const lxb_char_t *value, size_t value_len,
                                  lxb_ns_id_t ns)
{
    lxb_html_select_element_t *select = lxb_html_interface_select(element);

    if (name == LXB_DOM_ATTR_SIZE) {
        (void) lxb_html_select_selectedness_update(select);
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_html_select_attr_steps_remove(lxb_dom_element_t *element,
                                  lxb_dom_attr_id_t name,
                                  const lxb_char_t *old_value, size_t old_len,
                                  const lxb_char_t *value, size_t value_len,
                                  lxb_ns_id_t ns)
{
    lxb_html_option_element_t *first = NULL;
    lxb_html_select_element_t *select = lxb_html_interface_select(element);

    if (name == LXB_DOM_ATTR_SIZE) {
        (void) lxb_html_select_selectedness_update(select);
    }
    else if (name == LXB_DOM_ATTR_MULTIPLE) {
        (void) lxb_html_select_list_of_options(select,
                                               lxb_html_select_first_selected_cb,
                                               &first);

        (void) lxb_html_select_selectedness_setting_algorithm(select);
    }

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_html_select_first_selected_cb(lxb_html_select_element_t *el,
                                  lxb_html_option_element_t *option, void *ctx)
{
    lxb_html_option_element_t **first = ctx;

    if (option->selectedness) {
        if (*first == NULL) {
            *first = option;
        }
        else {
            option->selectedness = false;
        }
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_html_select_element_pop_open_elements(lxb_dom_node_t *node)
{
    lxb_dom_exception_code_t code;
    lxb_html_select_element_t *select;
    lxb_html_option_element_t *option;
    lxb_html_selectedcontent_element_t *sc;

    if (lxb_dom_document_opt(node->owner_document)
        & LXB_DOM_DOCUMENT_OPT_WO_EVENTS)
    {
        return LXB_STATUS_OK;
    }

    select = lxb_html_interface_select(node);

    code = lxb_html_select_selectedness_set(select, &option);
    if (code != LXB_DOM_EXCEPTION_OK) {
        return LXB_STATUS_ERROR;
    }

    if (option == NULL) {
        return LXB_STATUS_OK;
    }

    sc = lxb_html_select_get_enabled_selectedcontent(select);
    if (sc == NULL) {
        return LXB_STATUS_OK;
    }

    code = lxb_html_selectedcontent_clone_option(sc, option);

    return (code == LXB_DOM_EXCEPTION_OK) ? LXB_STATUS_OK : LXB_STATUS_ERROR;
}

lxb_status_t
lxb_html_select_list_of_options(lxb_html_select_element_t *el,
                                lxb_html_select_options_cb_f walker_cb, void *ctx)
{
    return lxb_html_select_options_walk(el, lxb_dom_interface_node(el), false,
                                        walker_cb, ctx);
}

static lxb_status_t
lxb_html_select_options_walk(lxb_html_select_element_t *el,
                             lxb_dom_node_t *root, bool in_optgroup,
                             lxb_html_select_options_cb_f walker_cb, void *ctx)
{
    bool skip;
    lxb_status_t status;
    lxb_dom_node_t *node;

    node = root->first_child;

    while (node != NULL) {
        if (node->local_name == LXB_TAG_OPTION && node->ns == LXB_NS_HTML) {
            status = walker_cb(el, lxb_html_interface_option(node), ctx);
            if (status != LXB_STATUS_OK) {
                return status;
            }
        }

        skip = false;

        if (node->ns == LXB_NS_HTML) {
            switch (node->local_name) {
                case LXB_TAG_SELECT:
                case LXB_TAG_DATALIST:
                case LXB_TAG_HR:
                case LXB_TAG_OPTION:
                case LXB_TAG_SELECTEDCONTENT:
                    skip = true;
                    break;

                case LXB_TAG_OPTGROUP:
                    skip = in_optgroup
                           || lxb_html_select_in_optgroup(node->parent, root);
                    break;

                default:
                    break;
            }
        }

        if (node->first_child != NULL && !skip) {
            node = node->first_child;
        }
        else {
            while(node != root && node->next == NULL) {
                node = node->parent;
            }

            if (node == root) {
                break;
            }

            node = node->next;
        }
    }

    return LXB_STATUS_OK;
}
