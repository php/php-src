/*
 * Copyright (C) 2018 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/html/interfaces/title_element.h"
#include "lexbor/html/interfaces/document.h"
#include "lexbor/dom/interfaces/text.h"


typedef struct {
    lexbor_str_t strict;
    lexbor_str_t raw;
}
lxb_html_title_element_texts_t;


static lxb_html_title_element_texts_t *
lxb_html_title_element_texts(lxb_html_title_element_t *title);

static size_t
lxb_html_title_element_length(lxb_html_title_element_t *title,
                              lxb_dom_node_t **first, size_t *count);

static lxb_char_t *
lxb_html_title_element_join(lxb_html_title_element_t *title, lexbor_str_t *str,
                            size_t length);


lxb_html_title_element_t *
lxb_html_title_element_interface_create(lxb_html_document_t *document)
{
    lxb_html_title_element_t *element;

    element = lexbor_mraw_calloc(document->dom_document.mraw,
                                 sizeof(lxb_html_title_element_t));
    if (element == NULL) {
        return NULL;
    }

    lxb_dom_node_t *node = lxb_dom_interface_node(element);

    node->owner_document = lxb_html_document_original_ref(document);
    node->type = LXB_DOM_NODE_TYPE_ELEMENT;

    return element;
}

lxb_html_title_element_t *
lxb_html_title_element_interface_destroy(lxb_html_title_element_t *title)
{
    lxb_html_title_element_texts_t *texts;
    lxb_dom_document_t *doc = lxb_dom_interface_node(title)->owner_document;

    texts = (lxb_html_title_element_texts_t *) title->strict_text;

    (void) lxb_dom_node_interface_destroy(lxb_dom_interface_node(title));

    if (texts != NULL) {
        lexbor_str_destroy(&texts->strict, doc->text, false);
        lexbor_str_destroy(&texts->raw, doc->text, false);
        lxb_dom_document_destroy_struct(doc, texts);
    }

    return NULL;
}

const lxb_char_t *
lxb_html_title_element_text(lxb_html_title_element_t *title, size_t *len)
{
    size_t length, count;
    lxb_dom_node_t *first;
    lxb_dom_character_data_t *ch_data;
    lxb_html_title_element_texts_t *texts;

    length = lxb_html_title_element_length(title, &first, &count);

    if (count == 0) {
        goto failed;
    }

    if (count == 1) {
        ch_data = lxb_dom_interface_character_data(first);

        if (len != NULL) {
            *len = ch_data->data.length;
        }

        return ch_data->data.data;
    }

    texts = lxb_html_title_element_texts(title);
    if (texts == NULL) {
        goto failed;
    }

    if (lxb_html_title_element_join(title, &texts->raw, length) == NULL) {
        goto failed;
    }

    if (len != NULL) {
        *len = texts->raw.length;
    }

    return texts->raw.data;

failed:

    if (len != NULL) {
        *len = 0;
    }

    return NULL;
}

const lxb_char_t *
lxb_html_title_element_strict_text(lxb_html_title_element_t *title, size_t *len)
{
    size_t length, count;
    lxb_dom_node_t *first;
    lxb_html_title_element_texts_t *texts;

    length = lxb_html_title_element_length(title, &first, &count);

    if (count == 0) {
        goto failed;
    }

    texts = lxb_html_title_element_texts(title);
    if (texts == NULL) {
        goto failed;
    }

    if (lxb_html_title_element_join(title, &texts->strict, length) == NULL) {
        goto failed;
    }

    lexbor_str_strip_collapse_whitespace(&texts->strict);

    if (len != NULL) {
        *len = texts->strict.length;
    }

    return texts->strict.data;

failed:

    if (len != NULL) {
        *len = 0;
    }

    return NULL;
}

static lxb_html_title_element_texts_t *
lxb_html_title_element_texts(lxb_html_title_element_t *title)
{
    lxb_dom_document_t *doc;

    if (title->strict_text == NULL) {
        doc = lxb_dom_interface_node(title)->owner_document;

        title->strict_text = lxb_dom_document_create_struct(doc,
                                       sizeof(lxb_html_title_element_texts_t));
    }

    return (lxb_html_title_element_texts_t *) title->strict_text;
}

static size_t
lxb_html_title_element_length(lxb_html_title_element_t *title,
                              lxb_dom_node_t **first, size_t *count)
{
    size_t length;
    lxb_dom_node_t *node;

    length = 0;

    *first = NULL;
    *count = 0;

    for (node = lxb_dom_interface_node(title)->first_child;
         node != NULL; node = node->next)
    {
        if (node->type == LXB_DOM_NODE_TYPE_TEXT
            || node->type == LXB_DOM_NODE_TYPE_CDATA_SECTION)
        {
            if (*first == NULL) {
                *first = node;
            }

            *count += 1;
            length += lxb_dom_interface_character_data(node)->data.length;
        }
    }

    return length;
}

static lxb_char_t *
lxb_html_title_element_join(lxb_html_title_element_t *title, lexbor_str_t *str,
                            size_t length)
{
    lxb_char_t *pos;
    lxb_dom_node_t *node;
    const lexbor_str_t *data;
    lxb_dom_document_t *doc = lxb_dom_interface_node(title)->owner_document;

    if (str->data == NULL) {
        if (lexbor_str_init(str, doc->text, length) == NULL) {
            return NULL;
        }
    }
    else if (str->length < length) {
        if (lexbor_str_realloc(str, doc->text, length + 1) == NULL) {
            return NULL;
        }
    }

    pos = str->data;

    for (node = lxb_dom_interface_node(title)->first_child;
         node != NULL; node = node->next)
    {
        if (node->type == LXB_DOM_NODE_TYPE_TEXT
            || node->type == LXB_DOM_NODE_TYPE_CDATA_SECTION)
        {
            data = &lxb_dom_interface_character_data(node)->data;

            if (data->length != 0) {
                memcpy(pos, data->data, sizeof(lxb_char_t) * data->length);
                pos += data->length;
            }
        }
    }

    str->data[length] = 0x00;
    str->length = length;

    return str->data;
}
