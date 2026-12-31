/*
  +----------------------------------------------------------------------+
  | Copyright © The PHP Group and Contributors.                          |
  +----------------------------------------------------------------------+
  | This source file is subject to the Modified BSD License that is      |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at <https://www.php.net/license/>.        |
  |                                                                      |
  | SPDX-License-Identifier: BSD-3-Clause                                |
  +----------------------------------------------------------------------+
  | Authors: Brad Lafountain <rodif_bl@yahoo.com>                        |
  |          Shane Caraveo <shane@caraveo.com>                           |
  |          Dmitry Stogov <dmitry@php.net>                              |
  +----------------------------------------------------------------------+
*/

#include "php_soap.h"
#include "libxml/uri.h"

static int schema_simpleType(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr simpleType, sdlTypePtr cur_type);
static int schema_complexType(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr compType, sdlTypePtr cur_type);
static int schema_list(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr listType, sdlTypePtr cur_type);
static int schema_union(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr unionType, sdlTypePtr cur_type);
static int schema_simpleContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr simpCompType, sdlTypePtr cur_type);
static int schema_restriction_simpleContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr restType, sdlTypePtr cur_type, int simpleType);
static int schema_restriction_complexContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr restType, sdlTypePtr cur_type);
static int schema_extension_simpleContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr extType, sdlTypePtr cur_type);
static int schema_extension_complexContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr extType, sdlTypePtr cur_type);
static int schema_sequence(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr seqType, sdlTypePtr cur_type, sdlContentModelPtr model);
static int schema_all(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr extType, sdlTypePtr cur_type, sdlContentModelPtr model);
static int schema_choice(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr choiceType, sdlTypePtr cur_type, sdlContentModelPtr model);
static int schema_group(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr groupType, sdlTypePtr cur_type, sdlContentModelPtr model);
static int schema_any(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr extType, sdlTypePtr cur_type, sdlContentModelPtr model);
static int schema_element(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr element, sdlTypePtr cur_type, sdlContentModelPtr model);
static int schema_attribute(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr attrType, sdlTypePtr cur_type, sdlCtx *ctx);
static int schema_attributeGroup(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr attrType, sdlTypePtr cur_type, sdlCtx *ctx);

static int schema_restriction_var_int(xmlNodePtr val, sdlRestrictionIntPtr *valptr);

static int schema_restriction_var_char(xmlNodePtr val, sdlRestrictionCharPtr *valptr);

static bool schema_type_fixup(sdlCtx *ctx, sdlTypePtr type);

static bool node_is_equal_xsd(xmlNodePtr node, const char *name)
{
	static const char *ns[] = {
		XSD_NAMESPACE,
		XSD_DRAFT_2000_NAMESPACE,
		XSD_1999_NAMESPACE,
		NULL
	};

	return node_is_equal_ex_one_of(node, name, ns);
}

static bool schema_parse_int(const xmlChar *value, const char *name, bool allow_negative, int *result)
{
	const char *str = (const char *) value;
	zend_long lval = 0;
	int oflow_info = 0;
	uint8_t type = is_numeric_string_ex(str, strlen(str), &lval, NULL, true, &oflow_info, NULL);

	if (type != IS_LONG) {
		errno = 0;
		lval = ZEND_STRTOL(str, NULL, 10);
		if (UNEXPECTED(oflow_info || (errno == ERANGE && lval != 0))) {
			soap_throw_error("Parsing Schema: %s value is out of range", name);
			return false;
		}
	}

	if (UNEXPECTED(!ZEND_IN_RANGE_OF(lval, int) || (!allow_negative && lval < 0))) {
		soap_throw_error("Parsing Schema: %s value is out of range", name);
		return false;
	}

	*result = (int) lval;
	return true;
}

static encodePtr create_encoder(sdlPtr sdl, sdlTypePtr cur_type, const xmlChar *ns, const xmlChar *type)
{
	smart_str nscat = {0};
	encodePtr enc, enc_ptr;

	if (sdl->encoders == NULL) {
		sdl->encoders = emalloc(sizeof(HashTable));
		zend_hash_init(sdl->encoders, 0, NULL, delete_encoder, 0);
	}
	smart_str_appends(&nscat, (char*)ns);
	smart_str_appendc(&nscat, ':');
	smart_str_appends(&nscat, (char*)type);
	smart_str_0(&nscat);
	if ((enc_ptr = zend_hash_find_ptr(sdl->encoders, nscat.s)) != NULL) {
		enc = enc_ptr;
		if (enc->details.ns) {
			efree(enc->details.ns);
		}
		if (enc->details.type_str) {
			efree(enc->details.type_str);
		}
		if (enc->details.clark_notation) {
			zend_string_release_ex(enc->details.clark_notation, 0);
		}
	} else {
		enc_ptr = NULL;
		enc = emalloc(sizeof(encode));
	}
	memset(enc, 0, sizeof(encode));

	enc->details.ns = estrdup((char*)ns);
	enc->details.type_str = estrdup((char*)type);
	enc->details.sdl_type = cur_type;
	if (enc->details.ns != NULL){
		enc->details.clark_notation = zend_strpprintf(0, "{%s}%s", enc->details.ns, enc->details.type_str);
	}
	enc->to_xml = sdl_guess_convert_xml;
	enc->to_zval = sdl_guess_convert_zval;

	if (enc_ptr == NULL) {
		zend_hash_update_ptr(sdl->encoders, nscat.s, enc);
	}
	smart_str_free(&nscat);
	return enc;
}

static encodePtr get_create_encoder(sdlPtr sdl, sdlTypePtr cur_type, const xmlChar *ns, const xmlChar *type)
{
	encodePtr enc = get_encoder(sdl, (char*)ns, (char*)type);
	if (enc == NULL) {
		enc = create_encoder(sdl, cur_type, ns, type);
	}
	return enc;
}

static bool schema_load_file(sdlCtx *ctx, xmlAttrPtr ns, xmlChar *location, xmlAttrPtr tns, int import) {
	if (location != NULL &&
	    !zend_hash_str_exists(&ctx->docs, (char*)location, xmlStrlen(location))) {
		xmlDocPtr doc;
		xmlNodePtr schema;
		xmlAttrPtr new_tns;

		sdl_set_uri_credentials(ctx, (char*)location);
		doc = soap_xmlParseFile((char*)location);
		sdl_restore_uri_credentials(ctx);

		if (doc == NULL) {
			soap_throw_error("Parsing Schema: can't import schema from '%s'", location);
			return false;
		}
		schema = get_node(doc->children, "schema");
		if (schema == NULL) {
			soap_throw_error("Parsing Schema: can't import schema from '%s'", location);
			xmlFreeDoc(doc);
			return false;
		}
		new_tns = get_attribute(schema->properties, "targetNamespace");
		if (import) {
			if (ns != NULL && (new_tns == NULL || xmlStrcmp(ns->children->content, new_tns->children->content) != 0)) {
				if (new_tns == NULL) {
					soap_throw_error("Parsing Schema: can't import schema from '%s', missing 'targetNamespace', expected '%s'", location, ns->children->content);
				} else {
					soap_throw_error("Parsing Schema: can't import schema from '%s', unexpected 'targetNamespace'='%s', expected '%s'", location, new_tns->children->content, ns->children->content);
				}
				xmlFreeDoc(doc);
				return false;
			}
			if (ns == NULL && new_tns != NULL) {
				soap_throw_error("Parsing Schema: can't import schema from '%s', unexpected 'targetNamespace'='%s', expected no 'targetNamespace'", location, new_tns->children->content);
				xmlFreeDoc(doc);
				return false;
			}
		} else {
			new_tns = get_attribute(schema->properties, "targetNamespace");
			if (new_tns == NULL) {
				if (tns != NULL) {
					xmlSetProp(schema, BAD_CAST("targetNamespace"), tns->children->content);
				}
			} else if (tns != NULL && xmlStrcmp(tns->children->content, new_tns->children->content) != 0) {
				soap_throw_error("Parsing Schema: can't include schema from '%s', different 'targetNamespace'", location);
				xmlFreeDoc(doc);
				return false;
			}
		}
		zend_hash_str_add_ptr(&ctx->docs, (char*)location, xmlStrlen(location), doc);
		return load_schema(ctx, schema);
	}
	return true;
}

/* Returned uri must be freed by the caller. */
xmlChar *schema_location_construct_uri(const xmlAttr *attribute)
{
	xmlChar *uri;
	xmlChar *base = xmlNodeGetBase(attribute->doc, attribute->parent);

	if (base == NULL) {
		uri = xmlBuildURI(attribute->children->content, attribute->doc->URL);
	} else {
		uri = xmlBuildURI(attribute->children->content, base);
		xmlFree(base);
	}

	return uri;
}

/*
2.6.1 xsi:type
2.6.2 xsi:nil
2.6.3 xsi:schemaLocation, xsi:noNamespaceSchemaLocation
*/

/*
<schema
  attributeFormDefault = (qualified | unqualified) : unqualified
  blockDefault = (#all | List of (extension | restriction | substitution))  : ''
  elementFormDefault = (qualified | unqualified) : unqualified
  finalDefault = (#all | List of (extension | restriction))  : ''
  id = ID
  targetNamespace = anyURI
  version = token
  xml:lang = language
  {any attributes with non-schema namespace . . .}>
  Content: ((include | import | redefine | annotation)*, (((simpleType | complexType | group | attributeGroup) | element | attribute | notation), annotation*)*)
</schema>
*/
bool load_schema(sdlCtx *ctx, xmlNodePtr schema)
{
	xmlNodePtr trav;
	xmlAttrPtr tns;

	if (!ctx->sdl->types) {
		ctx->sdl->types = emalloc(sizeof(HashTable));
		zend_hash_init(ctx->sdl->types, 0, NULL, delete_type, 0);
	}
	if (!ctx->attributes) {
		ctx->attributes = emalloc(sizeof(HashTable));
		zend_hash_init(ctx->attributes, 0, NULL, delete_attribute, 0);
	}
	if (!ctx->attributeGroups) {
		ctx->attributeGroups = emalloc(sizeof(HashTable));
		zend_hash_init(ctx->attributeGroups, 0, NULL, delete_type, 0);
	}

	tns = get_attribute(schema->properties, "targetNamespace");
	if (tns == NULL) {
		tns = xmlSetProp(schema, BAD_CAST("targetNamespace"), BAD_CAST(""));
		xmlNewNs(schema, BAD_CAST(""), NULL);
	}

	trav = schema->children;
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"include")) {
			xmlAttrPtr location;

			location = get_attribute(trav->properties, "schemaLocation");
			if (location == NULL) {
				soap_throw_error("Parsing Schema: include has no 'schemaLocation' attribute");
				return false;
			} else {
				xmlChar *uri = schema_location_construct_uri(location);
				bool loaded = schema_load_file(ctx, NULL, uri, tns, 0);
				xmlFree(uri);
				if (!loaded) {
					return false;
				}
			}

		} else if (node_is_equal_xsd(trav,"redefine")) {
			xmlAttrPtr location;

			location = get_attribute(trav->properties, "schemaLocation");
			if (location == NULL) {
				soap_throw_error("Parsing Schema: redefine has no 'schemaLocation' attribute");
				return false;
			} else {
				xmlChar *uri = schema_location_construct_uri(location);
				bool loaded = schema_load_file(ctx, NULL, uri, tns, 0);
				xmlFree(uri);
				if (!loaded) {
					return false;
				}
				/* TODO: <redefine> support */
			}

		} else if (node_is_equal_xsd(trav,"import")) {
			xmlAttrPtr ns, location;
			xmlChar *uri = NULL;

			ns = get_attribute(trav->properties, "namespace");
			location = get_attribute(trav->properties, "schemaLocation");

			if (ns != NULL && tns != NULL && xmlStrcmp(ns->children->content, tns->children->content) == 0) {
				if (location) {
					soap_throw_error("Parsing Schema: can't import schema from '%s', namespace must not match the enclosing schema 'targetNamespace'", location->children->content);
					return false;
				} else {
					soap_throw_error("Parsing Schema: can't import schema. Namespace must not match the enclosing schema 'targetNamespace'");
					return false;
				}
			}
			if (location) {
				uri = schema_location_construct_uri(location);
			}
			bool loaded = schema_load_file(ctx, ns, uri, tns, 1);
			if (uri != NULL) {xmlFree(uri);}
			if (!loaded) {
				return false;
			}
		} else if (node_is_equal_xsd(trav,"annotation")) {
			/* TODO: <annotation> support */
/* annotation cleanup
			xmlNodePtr tmp = trav;
			trav = trav->next;
			xmlUnlinkNode(tmp);
			xmlFreeNode(tmp);
			continue;
*/
		} else {
			break;
		}
		trav = trav->next;
	}

	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"simpleType")) {
			if (!schema_simpleType(ctx->sdl, tns, trav, NULL)) {
				return false;
			}
		} else if (node_is_equal_xsd(trav,"complexType")) {
			if (!schema_complexType(ctx->sdl, tns, trav, NULL)) {
				return false;
			}
		} else if (node_is_equal_xsd(trav,"group")) {
			if (!schema_group(ctx->sdl, tns, trav, NULL, NULL)) {
				return false;
			}
		} else if (node_is_equal_xsd(trav,"attributeGroup")) {
			if (!schema_attributeGroup(ctx->sdl, tns, trav, NULL, ctx)) {
				return false;
			}
		} else if (node_is_equal_xsd(trav,"element")) {
			if (!schema_element(ctx->sdl, tns, trav, NULL, NULL)) {
				return false;
			}
		} else if (node_is_equal_xsd(trav,"attribute")) {
			if (!schema_attribute(ctx->sdl, tns, trav, NULL, ctx)) {
				return false;
			}
		} else if (node_is_equal_xsd(trav,"notation")) {
			/* TODO: <notation> support */
		} else if (node_is_equal_xsd(trav,"annotation")) {
			/* TODO: <annotation> support */
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in schema", trav->name);
			return false;
		}
		trav = trav->next;
	}
	return true;
}

/*
<simpleType
  final = (#all | (list | union | restriction))
  id = ID
  name = NCName
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (restriction | list | union))
</simpleType>
*/
static int schema_simpleType(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr simpleType, sdlTypePtr cur_type)
{
	xmlNodePtr trav;
	xmlAttrPtr name, ns;

	ns = get_attribute(simpleType->properties, "targetNamespace");
	if (ns == NULL) {
		ns = tns;
	}

	name = get_attribute(simpleType->properties, "name");
	if (cur_type != NULL) {
		/* Anonymous type inside <element> or <restriction> */
		sdlTypePtr newType, ptr;

		newType = emalloc(sizeof(sdlType));
		memset(newType, 0, sizeof(sdlType));
		newType->kind = XSD_TYPEKIND_SIMPLE;
		if (name != NULL) {
			newType->name = estrdup((char*)name->children->content);
			newType->namens = estrdup((char*)ns->children->content);
		} else {
			newType->name = estrdup(cur_type->name);
			newType->namens = estrdup(cur_type->namens);
		}

		ptr = zend_hash_next_index_insert_ptr(sdl->types,  newType);

		if (sdl->encoders == NULL) {
			sdl->encoders = emalloc(sizeof(HashTable));
			zend_hash_init(sdl->encoders, 0, NULL, delete_encoder, 0);
		}
		cur_type->encode = emalloc(sizeof(encode));
		memset(cur_type->encode, 0, sizeof(encode));
		cur_type->encode->details.ns = estrdup(newType->namens);
		cur_type->encode->details.type_str = estrdup(newType->name);
		if (cur_type->encode->details.ns) {
			cur_type->encode->details.clark_notation = zend_strpprintf(0, "{%s}%s", cur_type->encode->details.ns, cur_type->encode->details.type_str);
		}
		cur_type->encode->details.sdl_type = ptr;
		cur_type->encode->to_xml = sdl_guess_convert_xml;
		cur_type->encode->to_zval = sdl_guess_convert_zval;
		zend_hash_next_index_insert_ptr(sdl->encoders,  cur_type->encode);

		cur_type =ptr;

	} else if (name != NULL) {
		sdlTypePtr newType, ptr;

		newType = emalloc(sizeof(sdlType));
		memset(newType, 0, sizeof(sdlType));
		newType->kind = XSD_TYPEKIND_SIMPLE;
		newType->name = estrdup((char*)name->children->content);
		newType->namens = estrdup((char*)ns->children->content);

		if (cur_type == NULL) {
			ptr = zend_hash_next_index_insert_ptr(sdl->types, newType);
		} else {
			if (cur_type->elements == NULL) {
				cur_type->elements = emalloc(sizeof(HashTable));
				zend_hash_init(cur_type->elements, 0, NULL, delete_type, 0);
			}
			ptr = zend_hash_str_update_ptr(cur_type->elements, newType->name, strlen(newType->name), newType);
		}
		cur_type = ptr;

		create_encoder(sdl, cur_type, ns->children->content, name->children->content);
	} else {
		soap_throw_error("Parsing Schema: simpleType has no 'name' attribute");
		return FALSE;
	}

	trav = simpleType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav,"restriction")) {
			if (!schema_restriction_simpleContent(sdl, tns, trav, cur_type, 1)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"list")) {
			cur_type->kind = XSD_TYPEKIND_LIST;
			if (!schema_list(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"union")) {
			cur_type->kind = XSD_TYPEKIND_UNION;
			if (!schema_union(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in simpleType", trav->name);
			return FALSE;
		}
	} else {
		soap_throw_error("Parsing Schema: expected <restriction>, <list> or <union> in simpleType");
		return FALSE;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in simpleType", trav->name);
		return FALSE;
	}

	return TRUE;
}

/*
<list
  id = ID
  itemType = QName
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (simpleType?))
</list>
*/
static int schema_list(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr listType, sdlTypePtr cur_type)
{
	xmlNodePtr trav;
	xmlAttrPtr itemType;

	itemType = get_attribute(listType->properties, "itemType");
	if (itemType != NULL) {
		const char *type;
		char *ns;
		xmlNsPtr nsptr;

		parse_namespace(itemType->children->content, &type, &ns);
		nsptr = xmlSearchNs(listType->doc, listType, BAD_CAST(ns));
		if (nsptr != NULL) {
			sdlTypePtr newType;

			newType = emalloc(sizeof(sdlType));
			memset(newType, 0, sizeof(sdlType));

			newType->name = estrdup(type);
			newType->namens = estrdup((char*)nsptr->href);

			newType->encode = get_create_encoder(sdl, newType, nsptr->href, BAD_CAST(type));

			if (cur_type->elements == NULL) {
				cur_type->elements = emalloc(sizeof(HashTable));
				zend_hash_init(cur_type->elements, 0, NULL, delete_type, 0);
			}
			zend_hash_next_index_insert_ptr(cur_type->elements, newType);
		}
		if (ns) {efree(ns);}
	}

	trav = listType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL && node_is_equal_xsd(trav,"simpleType")) {
		sdlTypePtr newType;

		if (itemType != NULL) {
			soap_throw_error("Parsing Schema: element has both 'itemType' attribute and subtype");
			return FALSE;
		}

		newType = emalloc(sizeof(sdlType));
		memset(newType, 0, sizeof(sdlType));

		{
			char buf[MAX_LENGTH_OF_LONG + 1];
			char *res = zend_print_long_to_buf(buf + sizeof(buf) - 1, zend_hash_num_elements(sdl->types));
			char *str = emalloc(sizeof("anonymous")-1 + (buf + sizeof(buf) - res));

			memcpy(str, "anonymous", sizeof("anonymous")-1);
			memcpy(str + sizeof("anonymous")-1, res, buf + sizeof(buf) - res);
			newType->name = str;
		}
		newType->namens = estrdup((char*)tns->children->content);

		if (cur_type->elements == NULL) {
			cur_type->elements = emalloc(sizeof(HashTable));
			zend_hash_init(cur_type->elements, 0, NULL, delete_type, 0);
		}
		zend_hash_next_index_insert_ptr(cur_type->elements, newType);

		if (!schema_simpleType(sdl, tns, trav, newType)) {
			return FALSE;
		}

		trav = trav->next;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in list", trav->name);
		return FALSE;
	}
	return TRUE;
}

/*
<union
  id = ID
  memberTypes = List of QName
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (simpleType*))
</union>
*/
static int schema_union(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr unionType, sdlTypePtr cur_type)
{
	xmlNodePtr trav;
	xmlAttrPtr memberTypes;

	memberTypes = get_attribute(unionType->properties, "memberTypes");
	if (memberTypes != NULL) {
		char *str, *start, *end, *next;
		const char *type;
		char *ns;
		xmlNsPtr nsptr;

		str = estrdup((char*)memberTypes->children->content);
		whiteSpace_collapse(BAD_CAST(str));
		start = str;
		while (start != NULL && *start != '\0') {
			end = strchr(start,' ');
			if (end == NULL) {
				next = NULL;
			} else {
				*end = '\0';
				next = end+1;
			}

			parse_namespace(BAD_CAST(start), &type, &ns);
			nsptr = xmlSearchNs(unionType->doc, unionType, BAD_CAST(ns));
			if (nsptr != NULL) {
				sdlTypePtr newType;

				newType = emalloc(sizeof(sdlType));
				memset(newType, 0, sizeof(sdlType));

				newType->name = estrdup(type);
				newType->namens = estrdup((char*)nsptr->href);

				newType->encode = get_create_encoder(sdl, newType, nsptr->href, BAD_CAST(type));

				if (cur_type->elements == NULL) {
					cur_type->elements = emalloc(sizeof(HashTable));
					zend_hash_init(cur_type->elements, 0, NULL, delete_type, 0);
				}
				zend_hash_next_index_insert_ptr(cur_type->elements, newType);
			}
			if (ns) {efree(ns);}

			start = next;
		}
		efree(str);
	}

	trav = unionType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"simpleType")) {
			sdlTypePtr newType;

			newType = emalloc(sizeof(sdlType));
			memset(newType, 0, sizeof(sdlType));

			{
				char buf[MAX_LENGTH_OF_LONG + 1];
				char *res = zend_print_long_to_buf(buf + sizeof(buf) - 1, zend_hash_num_elements(sdl->types));
				char *str = emalloc(sizeof("anonymous")-1 + (buf + sizeof(buf) - res));

				memcpy(str, "anonymous", sizeof("anonymous")-1);
				memcpy(str + sizeof("anonymous")-1, res, buf + sizeof(buf) - res);
				newType->name = str;
			}
			newType->namens = estrdup((char*)tns->children->content);

			if (cur_type->elements == NULL) {
				cur_type->elements = emalloc(sizeof(HashTable));
				zend_hash_init(cur_type->elements, 0, NULL, delete_type, 0);
			}
			zend_hash_next_index_insert_ptr(cur_type->elements, newType);

			if (!schema_simpleType(sdl, tns, trav, newType)) {
				return FALSE;
			}

		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in union", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in union", trav->name);
		return FALSE;
	}
	return TRUE;
}

/*
<simpleContent
  id = ID
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (restriction | extension))
</simpleContent>
*/
static int schema_simpleContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr simpCompType, sdlTypePtr cur_type)
{
	xmlNodePtr trav;

	trav = simpCompType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav, "restriction")) {
			cur_type->kind = XSD_TYPEKIND_RESTRICTION;
			if (!schema_restriction_simpleContent(sdl, tns, trav, cur_type, 0)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav, "extension")) {
			cur_type->kind = XSD_TYPEKIND_EXTENSION;
			if (!schema_extension_simpleContent(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in simpleContent", trav->name);
			return FALSE;
		}
	} else {
		soap_throw_error("Parsing Schema: expected <restriction> or <extension> in simpleContent");
		return FALSE;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in simpleContent", trav->name);
		return FALSE;
	}

	return TRUE;
}

/*
simpleType:<restriction
  base = QName
  id = ID
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (simpleType?, (minExclusive | minInclusive | maxExclusive | maxInclusive | totalDigits | fractionDigits | length | minLength | maxLength | enumeration | whiteSpace | pattern)*)?)
</restriction>
simpleContent:<restriction
  base = QName
  id = ID
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (simpleType?, (minExclusive | minInclusive | maxExclusive | maxInclusive | totalDigits | fractionDigits | length | minLength | maxLength | enumeration | whiteSpace | pattern)*)?, ((attribute | attributeGroup)*, anyAttribute?))
</restriction>
*/
static int schema_restriction_simpleContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr restType, sdlTypePtr cur_type, int simpleType)
{
	xmlNodePtr trav;
	xmlAttrPtr base;

	base = get_attribute(restType->properties, "base");
	if (base != NULL) {
		const char *type;
		char *ns;
		xmlNsPtr nsptr;

		parse_namespace(base->children->content, &type, &ns);
		nsptr = xmlSearchNs(restType->doc, restType, BAD_CAST(ns));
		if (nsptr != NULL) {
			cur_type->encode = get_create_encoder(sdl, cur_type, nsptr->href, BAD_CAST(type));
		}
		if (ns) {efree(ns);}
	} else if (!simpleType) {
		soap_throw_error("Parsing Schema: restriction has no 'base' attribute");
		return FALSE;
	}

	if (cur_type->restrictions == NULL) {
		cur_type->restrictions = emalloc(sizeof(sdlRestrictions));
		memset(cur_type->restrictions, 0, sizeof(sdlRestrictions));
	}

	trav = restType->children;
	if (trav != NULL && node_is_equal_xsd(trav, "annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL && node_is_equal_xsd(trav, "simpleType")) {
		if (!schema_simpleType(sdl, tns, trav, cur_type)) {
			return FALSE;
		}
		trav = trav->next;
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav, "minExclusive")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->minExclusive)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "minInclusive")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->minInclusive)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "maxExclusive")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->maxExclusive)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "maxInclusive")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->maxInclusive)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "totalDigits")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->totalDigits)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "fractionDigits")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->fractionDigits)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "length")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->length)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "minLength")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->minLength)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "maxLength")) {
			if (!schema_restriction_var_int(trav, &cur_type->restrictions->maxLength)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "whiteSpace")) {
			if (!schema_restriction_var_char(trav, &cur_type->restrictions->whiteSpace)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "pattern")) {
			if (!schema_restriction_var_char(trav, &cur_type->restrictions->pattern)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav, "enumeration")) {
			sdlRestrictionCharPtr enumval = NULL;

			if (!schema_restriction_var_char(trav, &enumval)) {
				delete_restriction_var_char_int(enumval);
				return FALSE;
			}
			if (cur_type->restrictions->enumeration == NULL) {
				cur_type->restrictions->enumeration = emalloc(sizeof(HashTable));
				zend_hash_init(cur_type->restrictions->enumeration, 0, NULL, delete_restriction_var_char, 0);
			}
			if (zend_hash_str_add_ptr(cur_type->restrictions->enumeration, enumval->value, strlen(enumval->value), enumval) == NULL) {
				delete_restriction_var_char_int(enumval);
			}
		} else {
			break;
		}
		trav = trav->next;
	}
	if (!simpleType) {
		while (trav != NULL) {
			if (node_is_equal_xsd(trav,"attribute")) {
				if (!schema_attribute(sdl, tns, trav, cur_type, NULL)) {
					return FALSE;
				}
			} else if (node_is_equal_xsd(trav,"attributeGroup")) {
				if (!schema_attributeGroup(sdl, tns, trav, cur_type, NULL)) {
					return FALSE;
				}
			} else if (node_is_equal_xsd(trav,"anyAttribute")) {
				/* TODO: <anyAttribute> support */
				trav = trav->next;
				break;
			} else {
				soap_throw_error("Parsing Schema: unexpected <%s> in restriction", trav->name);
				return FALSE;
			}
			trav = trav->next;
		}
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in restriction", trav->name);
		return FALSE;
	}

	return TRUE;
}

/*
<restriction
  base = QName
  id = ID
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (group | all | choice | sequence)?, ((attribute | attributeGroup)*, anyAttribute?))
</restriction>
*/
static int schema_restriction_complexContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr restType, sdlTypePtr cur_type)
{
	xmlAttrPtr base;
	xmlNodePtr trav;

	base = get_attribute(restType->properties, "base");
	if (base != NULL) {
		const char *type;
		char *ns;
		xmlNsPtr nsptr;

		parse_namespace(base->children->content, &type, &ns);
		nsptr = xmlSearchNs(restType->doc, restType, BAD_CAST(ns));
		if (nsptr != NULL) {
			cur_type->encode = get_create_encoder(sdl, cur_type, nsptr->href, BAD_CAST(type));
		}
		if (ns) {efree(ns);}
	} else {
		soap_throw_error("Parsing Schema: restriction has no 'base' attribute");
		return FALSE;
	}

	trav = restType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav,"group")) {
			if (!schema_group(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"all")) {
			if (!schema_all(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"choice")) {
			if (!schema_choice(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"sequence")) {
			if (!schema_sequence(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		}
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"attribute")) {
			if (!schema_attribute(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"attributeGroup")) {
			if (!schema_attributeGroup(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"anyAttribute")) {
			/* TODO: <anyAttribute> support */
			trav = trav->next;
			break;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in restriction", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in restriction", trav->name);
		return FALSE;
	}

	return TRUE;
}

static int schema_restriction_var_int(xmlNodePtr val, sdlRestrictionIntPtr *valptr)
{
	xmlAttrPtr fixed, value;

	if ((*valptr) == NULL) {
		(*valptr) = emalloc(sizeof(sdlRestrictionInt));
	}
	memset((*valptr), 0, sizeof(sdlRestrictionInt));

	fixed = get_attribute(val->properties, "fixed");
	(*valptr)->fixed = FALSE;
	if (fixed != NULL) {
		if (!strncmp((char*)fixed->children->content, "true", sizeof("true")) ||
			!strncmp((char*)fixed->children->content, "1", sizeof("1")))
			(*valptr)->fixed = TRUE;
	}

	value = get_attribute(val->properties, "value");
	if (value == NULL) {
		soap_throw_error("Parsing Schema: missing restriction value");
		return FALSE;
	}

	return schema_parse_int(value->children->content, (const char *) val->name, true, &(*valptr)->value);
}

static int schema_restriction_var_char(xmlNodePtr val, sdlRestrictionCharPtr *valptr)
{
	xmlAttrPtr fixed, value;

	if ((*valptr) == NULL) {
		(*valptr) = emalloc(sizeof(sdlRestrictionChar));
	}
	memset((*valptr), 0, sizeof(sdlRestrictionChar));

	fixed = get_attribute(val->properties, "fixed");
	(*valptr)->fixed = FALSE;
	if (fixed != NULL) {
		if (!strncmp((char*)fixed->children->content, "true", sizeof("true")) ||
		    !strncmp((char*)fixed->children->content, "1", sizeof("1"))) {
			(*valptr)->fixed = TRUE;
		}
	}

	value = get_attribute(val->properties, "value");
	if (value == NULL) {
		soap_throw_error("Parsing Schema: missing restriction value");
		return FALSE;
	}

	(*valptr)->value = estrdup((char*)value->children->content);
	return TRUE;
}

/*
From simpleContent (not supported):
<extension
  base = QName
  id = ID
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, ((attribute | attributeGroup)*, anyAttribute?))
</extension>
*/
static int schema_extension_simpleContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr extType, sdlTypePtr cur_type)
{
	xmlNodePtr trav;
	xmlAttrPtr base;

	base = get_attribute(extType->properties, "base");
	if (base != NULL) {
		const char *type;
		char *ns;
		xmlNsPtr nsptr;

		parse_namespace(base->children->content, &type, &ns);
		nsptr = xmlSearchNs(extType->doc, extType, BAD_CAST(ns));
		if (nsptr != NULL) {
			cur_type->encode = get_create_encoder(sdl, cur_type, nsptr->href, BAD_CAST(type));
		}
		if (ns) {efree(ns);}
	} else {
		soap_throw_error("Parsing Schema: extension has no 'base' attribute");
		return FALSE;
	}

	trav = extType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"attribute")) {
			if (!schema_attribute(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"attributeGroup")) {
			if (!schema_attributeGroup(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"anyAttribute")) {
			/* TODO: <anyAttribute> support */
			trav = trav->next;
			break;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in extension", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in extension", trav->name);
		return FALSE;
	}
	return TRUE;
}

/*
From complexContent:
<extension
  base = QName
  id = ID
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, ((group | all | choice | sequence)?, ((attribute | attributeGroup)*, anyAttribute?)))
</extension>
*/
static int schema_extension_complexContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr extType, sdlTypePtr cur_type)
{
	xmlNodePtr trav;
	xmlAttrPtr base;

	base = get_attribute(extType->properties, "base");
	if (base != NULL) {
		const char *type;
		char *ns;
		xmlNsPtr nsptr;

		parse_namespace(base->children->content, &type, &ns);
		nsptr = xmlSearchNs(extType->doc, extType, BAD_CAST(ns));
		if (nsptr != NULL) {
			cur_type->encode = get_create_encoder(sdl, cur_type, nsptr->href, BAD_CAST(type));
		}
		if (ns) {efree(ns);}
	} else {
		soap_throw_error("Parsing Schema: extension has no 'base' attribute");
		return FALSE;
	}

	trav = extType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav,"group")) {
			if (!schema_group(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"all")) {
			if (!schema_all(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"choice")) {
			if (!schema_choice(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"sequence")) {
			if (!schema_sequence(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
			trav = trav->next;
		}
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"attribute")) {
			if (!schema_attribute(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"attributeGroup")) {
			if (!schema_attributeGroup(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"anyAttribute")) {
			/* TODO: <anyAttribute> support */
			trav = trav->next;
			break;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in extension", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in extension", trav->name);
		return FALSE;
	}
	return TRUE;
}

static bool schema_min_max(xmlNodePtr node, sdlContentModelPtr model)
{
	xmlAttrPtr attr = get_attribute(node->properties, "minOccurs");

	if (attr) {
		if (!schema_parse_int(attr->children->content, "minOccurs", false, &model->min_occurs)) {
			return false;
		}
	} else {
		model->min_occurs = 1;
	}

	attr = get_attribute(node->properties, "maxOccurs");
	if (attr) {
		if (!strncmp((char*)attr->children->content, "unbounded", sizeof("unbounded"))) {
			model->max_occurs = -1;
		} else if (!schema_parse_int(attr->children->content, "maxOccurs", false, &model->max_occurs)) {
			return false;
		}
	} else {
		model->max_occurs = 1;
	}
	return true;
}

/*
<all
  id = ID
  maxOccurs = 1 : 1
  minOccurs = (0 | 1) : 1
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, element*)
</all>
*/
static int schema_all(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr all, sdlTypePtr cur_type, sdlContentModelPtr model)
{
	xmlNodePtr trav;
	sdlContentModelPtr newModel;

	newModel = emalloc(sizeof(sdlContentModel));
	newModel->kind = XSD_CONTENT_ALL;
	newModel->u.content = emalloc(sizeof(HashTable));
	zend_hash_init(newModel->u.content, 0, NULL, delete_model, 0);
	if (model == NULL) {
		cur_type->model = newModel;
	} else {
		zend_hash_next_index_insert_ptr(model->u.content, newModel);
	}

	if (!schema_min_max(all, newModel)) {
		return FALSE;
	}

	trav = all->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"element")) {
			if (!schema_element(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in all", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	return TRUE;
}

/*
<group
  name = NCName
  Content: (annotation?, (all | choice | sequence))
</group>
<group
  name = NCName
  ref = QName>
  Content: (annotation?)
</group>
*/
static int schema_group(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr groupType, sdlTypePtr cur_type, sdlContentModelPtr model)
{
	xmlNodePtr trav;
	xmlAttrPtr ns, name, ref = NULL;
	sdlContentModelPtr newModel = NULL;

	ns = get_attribute(groupType->properties, "targetNamespace");
	if (ns == NULL) {
		ns = tns;
	}

	name = get_attribute(groupType->properties, "name");
	if (name == NULL) {
		name = ref = get_attribute(groupType->properties, "ref");
	}

	if (name) {
		smart_str key = {0};

		if (ref) {
			const char *type;
			char *ns;
			xmlNsPtr nsptr;

			parse_namespace(ref->children->content, &type, &ns);
			nsptr = xmlSearchNs(groupType->doc, groupType, BAD_CAST(ns));
			if (nsptr != NULL) {
				smart_str_appends(&key, (char*)nsptr->href);
			} else {
				xmlAttrPtr ns = get_attribute(groupType->properties, "targetNamespace");
				if (ns == NULL) {
					ns = tns;
				}
				if (ns) {
					smart_str_appends(&key, (char*)ns->children->content);
				}
			}
			smart_str_appendc(&key, ':');
			smart_str_appends(&key, type);
			smart_str_0(&key);

			newModel = emalloc(sizeof(sdlContentModel));
			newModel->kind = XSD_CONTENT_GROUP_REF;
			newModel->u.group_ref = estrndup(ZSTR_VAL(key.s), ZSTR_LEN(key.s));

			if (ns) {efree(ns);}
		} else {
			newModel = emalloc(sizeof(sdlContentModel));
			newModel->kind = XSD_CONTENT_SEQUENCE; /* will be redefined */
			newModel->u.content = emalloc(sizeof(HashTable));
			zend_hash_init(newModel->u.content, 0, NULL, delete_model, 0);

			smart_str_appends(&key, (char*)ns->children->content);
			smart_str_appendc(&key, ':');
			smart_str_appends(&key, (char*)name->children->content);
			smart_str_0(&key);
		}

		if (cur_type == NULL) {
			sdlTypePtr newType;

			newType = emalloc(sizeof(sdlType));
			memset(newType, 0, sizeof(sdlType));

			if (sdl->groups == NULL) {
				sdl->groups = emalloc(sizeof(HashTable));
				zend_hash_init(sdl->groups, 0, NULL, delete_type, 0);
			}
			if (zend_hash_add_ptr(sdl->groups, key.s, newType) == NULL) {
				zval zv;

				soap_throw_error("Parsing Schema: group '%s' already defined", ZSTR_VAL(key.s));
				smart_str_free(&key);
				ZVAL_PTR(&zv, newType);
				delete_type(&zv);
				ZVAL_PTR(&zv, newModel);
				delete_model(&zv);
				return FALSE;
			}

			cur_type = newType;
		}
		smart_str_free(&key);

		if (model == NULL) {
			cur_type->model = newModel;
		} else {
			zend_hash_next_index_insert_ptr(model->u.content, newModel);
		}
	} else {
		soap_throw_error("Parsing Schema: group has no 'name' nor 'ref' attributes");
		return FALSE;
	}

	if (!schema_min_max(groupType, newModel)) {
		return FALSE;
	}

	trav = groupType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav,"choice")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: group has both 'ref' attribute and subcontent");
				return FALSE;
			}
			newModel->kind = XSD_CONTENT_CHOICE;
			if (!schema_choice(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"sequence")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: group has both 'ref' attribute and subcontent");
				return FALSE;
			}
			newModel->kind = XSD_CONTENT_SEQUENCE;
			if (!schema_sequence(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"all")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: group has both 'ref' attribute and subcontent");
				return FALSE;
			}
			newModel->kind = XSD_CONTENT_ALL;
			if (!schema_all(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
			trav = trav->next;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in group", trav->name);
			return FALSE;
		}
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in group", trav->name);
		return FALSE;
	}
	return TRUE;
}
/*
<choice
  id = ID
  maxOccurs = (nonNegativeInteger | unbounded)  : 1
  minOccurs = nonNegativeInteger : 1
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (element | group | choice | sequence | any)*)
</choice>
*/
static int schema_choice(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr choiceType, sdlTypePtr cur_type, sdlContentModelPtr model)
{
	xmlNodePtr trav;
	sdlContentModelPtr newModel;

	newModel = emalloc(sizeof(sdlContentModel));
	newModel->kind = XSD_CONTENT_CHOICE;
	newModel->u.content = emalloc(sizeof(HashTable));
	zend_hash_init(newModel->u.content, 0, NULL, delete_model, 0);
	if (model == NULL) {
		cur_type->model = newModel;
	} else {
		zend_hash_next_index_insert_ptr(model->u.content, newModel);
	}

	if (!schema_min_max(choiceType, newModel)) {
		return FALSE;
	}

	trav = choiceType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"element")) {
			if (!schema_element(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"group")) {
			if (!schema_group(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"choice")) {
			if (!schema_choice(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"sequence")) {
			if (!schema_sequence(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"any")) {
			if (!schema_any(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in choice", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	return TRUE;
}

/*
<sequence
  id = ID
  maxOccurs = (nonNegativeInteger | unbounded)  : 1
  minOccurs = nonNegativeInteger : 1
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (element | group | choice | sequence | any)*)
</sequence>
*/
static int schema_sequence(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr seqType, sdlTypePtr cur_type, sdlContentModelPtr model)
{
	xmlNodePtr trav;
	sdlContentModelPtr newModel;

	newModel = emalloc(sizeof(sdlContentModel));
	newModel->kind = XSD_CONTENT_SEQUENCE;
	newModel->u.content = emalloc(sizeof(HashTable));
	zend_hash_init(newModel->u.content, 0, NULL, delete_model, 0);
	if (model == NULL) {
		cur_type->model = newModel;
	} else {
		zend_hash_next_index_insert_ptr(model->u.content, newModel);
	}

	if (!schema_min_max(seqType, newModel)) {
		return FALSE;
	}

	trav = seqType->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"element")) {
			if (!schema_element(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"group")) {
			if (!schema_group(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"choice")) {
			if (!schema_choice(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"sequence")) {
			if (!schema_sequence(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"any")) {
			if (!schema_any(sdl, tns, trav, cur_type, newModel)) {
				return FALSE;
			}
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in sequence", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	return TRUE;
}

/*
<any
  id = ID
  maxOccurs = (nonNegativeInteger | unbounded)  : 1
  minOccurs = nonNegativeInteger : 1
  namespace = ((##any | ##other) | List of (anyURI | (##targetNamespace | ##local)) )  : ##any
  processContents = (lax | skip | strict) : strict
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?)
</any>
*/
static int schema_any(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr anyType, sdlTypePtr cur_type, sdlContentModelPtr model)
{
	if (model != NULL) {
		sdlContentModelPtr newModel;

		newModel = emalloc(sizeof(sdlContentModel));
		newModel->kind = XSD_CONTENT_ANY;

		if (!schema_min_max(anyType, newModel)) {
			efree(newModel);
			return FALSE;
		}

		zend_hash_next_index_insert_ptr(model->u.content, newModel);
	}
	return TRUE;
}

/*
<complexContent
  id = ID
  mixed = boolean
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (restriction | extension))
</complexContent>
*/
static int schema_complexContent(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr compCont, sdlTypePtr cur_type)
{
	xmlNodePtr trav;

	trav = compCont->children;
	if (trav != NULL && node_is_equal_xsd(trav,"annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav, "restriction")) {
			cur_type->kind = XSD_TYPEKIND_RESTRICTION;
			if (!schema_restriction_complexContent(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav, "extension")) {
			cur_type->kind = XSD_TYPEKIND_EXTENSION;
			if (!schema_extension_complexContent(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in complexContent", trav->name);
			return FALSE;
		}
	} else {
		soap_throw_error("Parsing Schema: <restriction> or <extension> expected in complexContent");
		return FALSE;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in complexContent", trav->name);
		return FALSE;
	}

	return TRUE;
}

/*
<complexType
  abstract = boolean : false
  block = (#all | List of (extension | restriction))
  final = (#all | List of (extension | restriction))
  id = ID
  mixed = boolean : false
  name = NCName
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (simpleContent | complexContent | ((group | all | choice | sequence)?, ((attribute | attributeGroup)*, anyAttribute?))))
</complexType>
*/
static int schema_complexType(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr compType, sdlTypePtr cur_type)
{
	xmlNodePtr trav;
	xmlAttrPtr attrs, name, ns;

	attrs = compType->properties;
	ns = get_attribute(attrs, "targetNamespace");
	if (ns == NULL) {
		ns = tns;
	}

	name = get_attribute(attrs, "name");
	if (cur_type != NULL) {
		/* Anonymous type inside <element> */
		sdlTypePtr newType, ptr;

		newType = emalloc(sizeof(sdlType));
		memset(newType, 0, sizeof(sdlType));
		newType->kind = XSD_TYPEKIND_COMPLEX;
		if (name != NULL) {
			newType->name = estrdup((char*)name->children->content);
			newType->namens = estrdup((char*)ns->children->content);
		} else {
			newType->name = estrdup(cur_type->name);
			newType->namens = estrdup(cur_type->namens);
		}

		ptr = zend_hash_next_index_insert_ptr(sdl->types, newType);

		if (sdl->encoders == NULL) {
			sdl->encoders = emalloc(sizeof(HashTable));
			zend_hash_init(sdl->encoders, 0, NULL, delete_encoder, 0);
		}
		cur_type->encode = emalloc(sizeof(encode));
		memset(cur_type->encode, 0, sizeof(encode));
		cur_type->encode->details.ns = estrdup(newType->namens);
		cur_type->encode->details.type_str = estrdup(newType->name);
		if (cur_type->encode->details.ns) {
			cur_type->encode->details.clark_notation = zend_strpprintf(0, "{%s}%s", cur_type->encode->details.ns, cur_type->encode->details.type_str);
		}
		cur_type->encode->details.sdl_type = ptr;
		cur_type->encode->to_xml = sdl_guess_convert_xml;
		cur_type->encode->to_zval = sdl_guess_convert_zval;
		zend_hash_next_index_insert_ptr(sdl->encoders, cur_type->encode);

		cur_type = ptr;

	} else if (name) {
		sdlTypePtr newType, ptr;

		newType = emalloc(sizeof(sdlType));
		memset(newType, 0, sizeof(sdlType));
		newType->kind = XSD_TYPEKIND_COMPLEX;
		newType->name = estrdup((char*)name->children->content);
		newType->namens = estrdup((char*)ns->children->content);

		ptr = zend_hash_next_index_insert_ptr(sdl->types, newType);

		cur_type = ptr;
		create_encoder(sdl, cur_type, ns->children->content, name->children->content);
	} else {
		soap_throw_error("Parsing Schema: complexType has no 'name' attribute");
		return FALSE;
	}

	trav = compType->children;
	if (trav != NULL && node_is_equal_xsd(trav, "annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav,"simpleContent")) {
			if (!schema_simpleContent(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"complexContent")) {
			if (!schema_complexContent(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else {
			if (node_is_equal_xsd(trav,"group")) {
				if (!schema_group(sdl, tns, trav, cur_type, NULL)) {
					return FALSE;
				}
				trav = trav->next;
			} else if (node_is_equal_xsd(trav,"all")) {
				if (!schema_all(sdl, tns, trav, cur_type, NULL)) {
					return FALSE;
				}
				trav = trav->next;
			} else if (node_is_equal_xsd(trav,"choice")) {
				if (!schema_choice(sdl, tns, trav, cur_type, NULL)) {
					return FALSE;
				}
				trav = trav->next;
			} else if (node_is_equal_xsd(trav,"sequence")) {
				if (!schema_sequence(sdl, tns, trav, cur_type, NULL)) {
					return FALSE;
				}
				trav = trav->next;
			}
			while (trav != NULL) {
				if (node_is_equal_xsd(trav,"attribute")) {
					if (!schema_attribute(sdl, tns, trav, cur_type, NULL)) {
						return FALSE;
					}
				} else if (node_is_equal_xsd(trav,"attributeGroup")) {
					if (!schema_attributeGroup(sdl, tns, trav, cur_type, NULL)) {
						return FALSE;
					}
				} else if (node_is_equal_xsd(trav,"anyAttribute")) {
					/* TODO: <anyAttribute> support */
					trav = trav->next;
					break;
				} else {
					soap_throw_error("Parsing Schema: unexpected <%s> in complexType", trav->name);
					return FALSE;
				}
				trav = trav->next;
			}
		}
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in complexType", trav->name);
		return FALSE;
	}
	return TRUE;
}
/*
<element
  abstract = boolean : false
  block = (#all | List of (extension | restriction | substitution))
  default = string
  final = (#all | List of (extension | restriction))
  fixed = string
  form = (qualified | unqualified)
  id = ID
  maxOccurs = (nonNegativeInteger | unbounded)  : 1
  minOccurs = nonNegativeInteger : 1
  name = NCName
  nillable = boolean : false
  ref = QName
  substitutionGroup = QName
  type = QName
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, ((simpleType | complexType)?, (unique | key | keyref)*))
</element>
*/
static int schema_element(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr element, sdlTypePtr cur_type, sdlContentModelPtr model)
{
	xmlNodePtr trav;
	xmlAttrPtr attrs, attr, ns, name, type, ref = NULL;

	attrs = element->properties;
	ns = get_attribute(attrs, "targetNamespace");
	if (ns == NULL) {
		ns = tns;
	}

	name = get_attribute(attrs, "name");
	if (name == NULL) {
		name = ref = get_attribute(attrs, "ref");
	}

	if (name) {
		HashTable *addHash;
		sdlTypePtr newType;
		smart_str key = {0};

		newType = emalloc(sizeof(sdlType));
		memset(newType, 0, sizeof(sdlType));

		if (ref) {
			smart_str nscat = {0};
			const char *type;
			char *ns;
			xmlNsPtr nsptr;

			parse_namespace(ref->children->content, &type, &ns);
			nsptr = xmlSearchNs(element->doc, element, BAD_CAST(ns));
			if (nsptr != NULL) {
				smart_str_appends(&nscat, (char*)nsptr->href);
				newType->namens = estrdup((char*)nsptr->href);
			} else {
				xmlAttrPtr ns = get_attribute(attrs, "targetNamespace");
				if (ns == NULL) {
					ns = tns;
				}
				if (ns) {
					smart_str_appends(&nscat, (char*)ns->children->content);
				}
			}
			smart_str_appendc(&nscat, ':');
			smart_str_appends(&nscat, type);
			newType->name = estrdup(type);
			smart_str_0(&nscat);
			if (ns) {efree(ns);}
			newType->ref = estrndup(ZSTR_VAL(nscat.s), ZSTR_LEN(nscat.s));
			smart_str_free(&nscat);
		} else {
			newType->name = estrdup((char*)name->children->content);
			newType->namens = estrdup((char*)ns->children->content);
		}

		newType->nillable = FALSE;

		if (cur_type == NULL) {
			if (sdl->elements == NULL) {
				sdl->elements = emalloc(sizeof(HashTable));
				zend_hash_init(sdl->elements, 0, NULL, delete_type, 0);
			}
			addHash = sdl->elements;
			smart_str_appends(&key, newType->namens);
			smart_str_appendc(&key, ':');
			smart_str_appends(&key, newType->name);
		} else {
			if (cur_type->elements == NULL) {
				cur_type->elements = emalloc(sizeof(HashTable));
				zend_hash_init(cur_type->elements, 0, NULL, delete_type, 0);
			}
			addHash = cur_type->elements;
			smart_str_appends(&key, newType->name);
		}

		smart_str_0(&key);
		if (zend_hash_add_ptr(addHash, key.s, newType) == NULL) {
			if (cur_type == NULL) {
				zval zv;

				soap_throw_error("Parsing Schema: element '%s' already defined", ZSTR_VAL(key.s));
				smart_str_free(&key);
				ZVAL_PTR(&zv, newType);
				delete_type(&zv);
				return FALSE;
			} else {
				zend_hash_next_index_insert_ptr(addHash, newType);
			}
		}
		smart_str_free(&key);

		if (model != NULL) {
			sdlContentModelPtr newModel = emalloc(sizeof(sdlContentModel));

			newModel->kind = XSD_CONTENT_ELEMENT;
			newModel->u.element = newType;

			if (!schema_min_max(element, newModel)) {
				efree(newModel);
				return FALSE;
			}


			zend_hash_next_index_insert_ptr(model->u.content, newModel);
		}
		cur_type = newType;
	} else {
		soap_throw_error("Parsing Schema: element has no 'name' nor 'ref' attributes");
		return FALSE;
	}

	/* nillable = boolean : false */
	attrs = element->properties;
	attr = get_attribute(attrs, "nillable");
	if (attr) {
		if (ref != NULL) {
			soap_throw_error("Parsing Schema: element has both 'ref' and 'nillable' attributes");
			return FALSE;
		}
		if (!stricmp((char*)attr->children->content, "true") ||
			!stricmp((char*)attr->children->content, "1")) {
			cur_type->nillable = TRUE;
		} else {
			cur_type->nillable = FALSE;
		}
	} else {
		cur_type->nillable = FALSE;
	}

	attr = get_attribute(attrs, "fixed");
	if (attr) {
		if (ref != NULL) {
			soap_throw_error("Parsing Schema: element has both 'ref' and 'fixed' attributes");
			return FALSE;
		}
		cur_type->fixed = estrdup((char*)attr->children->content);
	}

	attr = get_attribute(attrs, "default");
	if (attr) {
		if (ref != NULL) {
			soap_throw_error("Parsing Schema: element has both 'default' and 'fixed' attributes");
			return FALSE;
		}
		cur_type->def = estrdup((char*)attr->children->content);
	}

	/* form */
	attr = get_attribute(attrs, "form");
	if (attr) {
		if (strncmp((char*)attr->children->content, "qualified", sizeof("qualified")) == 0) {
		  cur_type->form = XSD_FORM_QUALIFIED;
		} else if (strncmp((char*)attr->children->content, "unqualified", sizeof("unqualified")) == 0) {
		  cur_type->form = XSD_FORM_UNQUALIFIED;
		} else {
		  cur_type->form = XSD_FORM_DEFAULT;
		}
	} else {
	  cur_type->form = XSD_FORM_DEFAULT;
	}
	if (cur_type->form == XSD_FORM_DEFAULT) {
		xmlNodePtr parent = element->parent;
		while (parent) {
			if (node_is_equal_xsd(parent, "schema")) {
				xmlAttrPtr def;
				def = get_attribute(parent->properties, "elementFormDefault");
				if(def == NULL || strncmp((char*)def->children->content, "qualified", sizeof("qualified"))) {
					cur_type->form = XSD_FORM_UNQUALIFIED;
				} else {
					cur_type->form = XSD_FORM_QUALIFIED;
				}
				break;
			}
			parent = parent->parent;
		}
		if (parent == NULL) {
			cur_type->form = XSD_FORM_UNQUALIFIED;
		}
	}

	/* type = QName */
	type = get_attribute(attrs, "type");
	if (type) {
		const char *cptype;
		char *str_ns;
		xmlNsPtr nsptr;

		if (ref != NULL) {
			soap_throw_error("Parsing Schema: element has both 'ref' and 'type' attributes");
			return FALSE;
		}
		parse_namespace(type->children->content, &cptype, &str_ns);
		nsptr = xmlSearchNs(element->doc, element, BAD_CAST(str_ns));
		if (nsptr != NULL) {
			cur_type->encode = get_create_encoder(sdl, cur_type, nsptr->href, BAD_CAST(cptype));
		}
		if (str_ns) {efree(str_ns);}
	}

	trav = element->children;
	if (trav != NULL && node_is_equal_xsd(trav, "annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav,"simpleType")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: element has both 'ref' attribute and subtype");
				return FALSE;
			} else if (type != NULL) {
				soap_throw_error("Parsing Schema: element has both 'type' attribute and subtype");
				return FALSE;
			}
			if (!schema_simpleType(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		} else if (node_is_equal_xsd(trav,"complexType")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: element has both 'ref' attribute and subtype");
				return FALSE;
			} else if (type != NULL) {
				soap_throw_error("Parsing Schema: element has both 'type' attribute and subtype");
				return FALSE;
			}
			if (!schema_complexType(sdl, tns, trav, cur_type)) {
				return FALSE;
			}
			trav = trav->next;
		}
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"unique")) {
			/* TODO: <unique> support */
		} else if (node_is_equal_xsd(trav,"key")) {
			/* TODO: <key> support */
		} else if (node_is_equal_xsd(trav,"keyref")) {
			/* TODO: <keyref> support */
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in element", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}

	return TRUE;
}

/*
<attribute
  default = string
  fixed = string
  form = (qualified | unqualified)
  id = ID
  name = NCName
  ref = QName
  type = QName
  use = (optional | prohibited | required) : optional
  {any attributes with non-schema namespace . . .}>
  Content: (annotation?, (simpleType?))
</attribute>
*/
static int schema_attribute(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr attrType, sdlTypePtr cur_type, sdlCtx *ctx)
{
	sdlAttributePtr newAttr;
	xmlAttrPtr attr, name, ref = NULL, type = NULL;
	xmlNodePtr trav;

	name = get_attribute(attrType->properties, "name");
	if (name == NULL) {
		name = ref = get_attribute(attrType->properties, "ref");
	}
	if (name) {
		HashTable *addHash;
		smart_str key = {0};

		newAttr = emalloc(sizeof(sdlAttribute));
		memset(newAttr, 0, sizeof(sdlAttribute));

		if (ref) {
			const char *attr_name;
			char *ns;
			xmlNsPtr nsptr;

			parse_namespace(ref->children->content, &attr_name, &ns);
			nsptr = xmlSearchNs(attrType->doc, attrType, BAD_CAST(ns));
			if (nsptr != NULL) {
				smart_str_appends(&key, (char*)nsptr->href);
				newAttr->namens = estrdup((char*)nsptr->href);
			} else {
				xmlAttrPtr ns = get_attribute(attrType->properties, "targetNamespace");
				if (ns == NULL) {
					ns = tns;
				}
				if (ns) {
					smart_str_appends(&key, (char*)ns->children->content);
				}
			}
			smart_str_appendc(&key, ':');
			smart_str_appends(&key, attr_name);
			smart_str_0(&key);
			newAttr->ref = estrndup(ZSTR_VAL(key.s), ZSTR_LEN(key.s));
			if (ns) {efree(ns);}
		} else {
			xmlAttrPtr ns;

			ns = get_attribute(attrType->properties, "targetNamespace");
			if (ns == NULL) {
				ns = tns;
			}
			if (ns != NULL) {
				smart_str_appends(&key, (char*)ns->children->content);
				smart_str_appendc(&key, ':');
				newAttr->namens = estrdup((char*)ns->children->content);
			}
			smart_str_appends(&key, (char*)name->children->content);
			smart_str_0(&key);
		}

		if (cur_type == NULL) {
			addHash = ctx->attributes;
		} else {
			if (cur_type->attributes == NULL) {
				cur_type->attributes = emalloc(sizeof(HashTable));
				zend_hash_init(cur_type->attributes, 0, NULL, delete_attribute, 0);
			}
			addHash = cur_type->attributes;
		}

		if (zend_hash_add_ptr(addHash, key.s, newAttr) == NULL) {
			zval zv;

			soap_throw_error("Parsing Schema: attribute '%s' already defined", ZSTR_VAL(key.s));
			smart_str_free(&key);
			ZVAL_PTR(&zv, newAttr);
			delete_attribute(&zv);
			return FALSE;
		}
		smart_str_free(&key);
	} else{
		soap_throw_error("Parsing Schema: attribute has no 'name' nor 'ref' attributes");
		return FALSE;
	}

	/* type = QName */
	type = get_attribute(attrType->properties, "type");
	if (type) {
		const char *cptype;
		char *str_ns;
		xmlNsPtr nsptr;

		if (ref != NULL) {
			soap_throw_error("Parsing Schema: attribute has both 'ref' and 'type' attributes");
			return FALSE;
		}
		parse_namespace(type->children->content, &cptype, &str_ns);
		nsptr = xmlSearchNs(attrType->doc, attrType, BAD_CAST(str_ns));
		if (nsptr != NULL) {
			newAttr->encode = get_create_encoder(sdl, cur_type, nsptr->href, BAD_CAST(cptype));
		}
		if (str_ns) {efree(str_ns);}
	}

	attr = attrType->properties;
	while (attr != NULL) {
		if (attr_is_equal(attr, "default")) {
			newAttr->def = estrdup((char*)attr->children->content);
		} else if (attr_is_equal(attr, "fixed")) {
			newAttr->fixed = estrdup((char*)attr->children->content);
		} else if (attr_is_equal(attr, "form")) {
			if (strncmp((char*)attr->children->content, "qualified", sizeof("qualified")) == 0) {
			  newAttr->form = XSD_FORM_QUALIFIED;
			} else if (strncmp((char*)attr->children->content, "unqualified", sizeof("unqualified")) == 0) {
			  newAttr->form = XSD_FORM_UNQUALIFIED;
			} else {
			  newAttr->form = XSD_FORM_DEFAULT;
			}
		} else if (attr_is_equal(attr, "id")) {
			/* skip */
		} else if (attr_is_equal(attr, "name")) {
			newAttr->name = estrdup((char*)attr->children->content);
		} else if (attr_is_equal(attr, "ref")) {
			/* already processed */
		} else if (attr_is_equal(attr, "type")) {
			/* already processed */
		} else if (attr_is_equal(attr, "use")) {
			if (strncmp((char*)attr->children->content, "prohibited", sizeof("prohibited")) == 0) {
			  newAttr->use = XSD_USE_PROHIBITED;
			} else if (strncmp((char*)attr->children->content, "required", sizeof("required")) == 0) {
			  newAttr->use = XSD_USE_REQUIRED;
			} else if (strncmp((char*)attr->children->content, "optional", sizeof("optional")) == 0) {
			  newAttr->use = XSD_USE_OPTIONAL;
			} else {
			  newAttr->use = XSD_USE_DEFAULT;
			}
		} else {
			xmlNsPtr nsPtr = attr->ns;

			if (nsPtr && strncmp((const char*) nsPtr->href, XSD_NAMESPACE, sizeof(XSD_NAMESPACE)) != 0) {
				smart_str key2 = {0};
				sdlExtraAttributePtr ext;
				xmlNsPtr nsptr;
				const char *value;
				char *ns;

				ext = emalloc(sizeof(sdlExtraAttribute));
				memset(ext, 0, sizeof(sdlExtraAttribute));
				parse_namespace(attr->children->content, &value, &ns);
				nsptr = xmlSearchNs(attr->doc, attr->parent, BAD_CAST(ns));
				if (nsptr) {
					ext->ns = estrdup((char*)nsptr->href);
					ext->val = estrdup(value);
				} else {
					ext->val = estrdup((char*)attr->children->content);
				}
				if (ns) {efree(ns);}

				if (!newAttr->extraAttributes) {
					newAttr->extraAttributes = emalloc(sizeof(HashTable));
					zend_hash_init(newAttr->extraAttributes, 0, NULL, delete_extra_attribute, 0);
				}

				smart_str_appends(&key2, (char*)nsPtr->href);
				smart_str_appendc(&key2, ':');
				smart_str_appends(&key2, (char*)attr->name);
				smart_str_0(&key2);
				zend_hash_add_ptr(newAttr->extraAttributes, key2.s, ext);
				smart_str_free(&key2);
			}
		}
		attr = attr->next;
	}
	if (newAttr->form == XSD_FORM_DEFAULT) {
		xmlNodePtr parent = attrType->parent;
		while (parent) {
			if (node_is_equal_xsd(parent, "schema")) {
				xmlAttrPtr def;
				def = get_attribute(parent->properties, "attributeFormDefault");
				if(def == NULL || strncmp((char*)def->children->content, "qualified", sizeof("qualified"))) {
					newAttr->form = XSD_FORM_UNQUALIFIED;
				} else {
					newAttr->form = XSD_FORM_QUALIFIED;
				}
				break;
			}
			parent = parent->parent;
		}
		if (parent == NULL) {
			newAttr->form = XSD_FORM_UNQUALIFIED;
		}
	}
	trav = attrType->children;
	if (trav != NULL && node_is_equal_xsd(trav, "annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	if (trav != NULL) {
		if (node_is_equal_xsd(trav,"simpleType")) {
			sdlTypePtr dummy_type;
			zval zv;

			if (ref != NULL) {
				soap_throw_error("Parsing Schema: attribute has both 'ref' attribute and subtype");
				return FALSE;
			} else if (type != NULL) {
				soap_throw_error("Parsing Schema: attribute has both 'type' attribute and subtype");
				return FALSE;
			}
			dummy_type = emalloc(sizeof(sdlType));
			memset(dummy_type, 0, sizeof(sdlType));
			{
				char buf[MAX_LENGTH_OF_LONG + 1];
				char *res = zend_print_long_to_buf(buf + sizeof(buf) - 1, zend_hash_num_elements(sdl->types));
				char *str = emalloc(sizeof("anonymous")-1 + (buf + sizeof(buf) - res));

				memcpy(str, "anonymous", sizeof("anonymous")-1);
				memcpy(str + sizeof("anonymous")-1, res, buf + sizeof(buf) - res);
				dummy_type->name = str;
			}
			dummy_type->namens = estrdup((char*)tns->children->content);
			bool parsed = schema_simpleType(sdl, tns, trav, dummy_type);
			newAttr->encode = dummy_type->encode;
			ZVAL_PTR(&zv, dummy_type);
			delete_type(&zv);
			if (!parsed) {
				return FALSE;
			}
			trav = trav->next;
		}
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in attribute", trav->name);
		return FALSE;
	}
	return TRUE;
}

static int schema_attributeGroup(sdlPtr sdl, xmlAttrPtr tns, xmlNodePtr attrGroup, sdlTypePtr cur_type, sdlCtx *ctx)
{
	xmlNodePtr trav;
	xmlAttrPtr name, ref = NULL;


	name = get_attribute(attrGroup->properties, "name");
	if (name == NULL) {
		name = ref = get_attribute(attrGroup->properties, "ref");
	}
	if (name) {
		if (cur_type == NULL) {
			xmlAttrPtr ns;
			sdlTypePtr newType;
			smart_str key = {0};

			ns = get_attribute(attrGroup->properties, "targetNamespace");
			if (ns == NULL) {
				ns = tns;
			}
			newType = emalloc(sizeof(sdlType));
			memset(newType, 0, sizeof(sdlType));
			newType->name = estrdup((char*)name->children->content);
			newType->namens = estrdup((char*)ns->children->content);

			smart_str_appends(&key, newType->namens);
			smart_str_appendc(&key, ':');
			smart_str_appends(&key, newType->name);
			smart_str_0(&key);

			if (zend_hash_add_ptr(ctx->attributeGroups, key.s, newType) == NULL) {
				zval zv;

				soap_throw_error("Parsing Schema: attributeGroup '%s' already defined", ZSTR_VAL(key.s));
				smart_str_free(&key);
				ZVAL_PTR(&zv, newType);
				delete_type(&zv);
				return FALSE;
			}
			cur_type = newType;
			smart_str_free(&key);
		} else if (ref) {
			sdlAttributePtr newAttr;
			const char *group_name;
			char *ns;
			smart_str key = {0};
			xmlNsPtr nsptr;

			if (cur_type->attributes == NULL) {
				cur_type->attributes = emalloc(sizeof(HashTable));
				zend_hash_init(cur_type->attributes, 0, NULL, delete_attribute, 0);
			}
			newAttr = emalloc(sizeof(sdlAttribute));
			memset(newAttr, 0, sizeof(sdlAttribute));

			parse_namespace(ref->children->content, &group_name, &ns);
			nsptr = xmlSearchNs(attrGroup->doc, attrGroup, BAD_CAST(ns));
			if (nsptr != NULL) {
				smart_str_appends(&key, (char*)nsptr->href);
			}
			smart_str_appendc(&key, ':');
			smart_str_appends(&key, group_name);
			smart_str_0(&key);
			newAttr->ref = estrndup(ZSTR_VAL(key.s), ZSTR_LEN(key.s));
			if (ns) {efree(ns);}
			smart_str_free(&key);

			zend_hash_next_index_insert_ptr(cur_type->attributes, newAttr);
			cur_type = NULL;
		}
	} else{
		soap_throw_error("Parsing Schema: attributeGroup has no 'name' nor 'ref' attributes");
		return FALSE;
	}

	trav = attrGroup->children;
	if (trav != NULL && node_is_equal_xsd(trav, "annotation")) {
		/* TODO: <annotation> support */
		trav = trav->next;
	}
	while (trav != NULL) {
		if (node_is_equal_xsd(trav,"attribute")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: attributeGroup has both 'ref' attribute and subattribute");
				return FALSE;
			}
			if (!schema_attribute(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"attributeGroup")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: attributeGroup has both 'ref' attribute and subattribute");
				return FALSE;
			}
			if (!schema_attributeGroup(sdl, tns, trav, cur_type, NULL)) {
				return FALSE;
			}
		} else if (node_is_equal_xsd(trav,"anyAttribute")) {
			if (ref != NULL) {
				soap_throw_error("Parsing Schema: attributeGroup has both 'ref' attribute and subattribute");
				return FALSE;
			}
			/* TODO: <anyAttribute> support */
			trav = trav->next;
			break;
		} else {
			soap_throw_error("Parsing Schema: unexpected <%s> in attributeGroup", trav->name);
			return FALSE;
		}
		trav = trav->next;
	}
	if (trav != NULL) {
		soap_throw_error("Parsing Schema: unexpected <%s> in attributeGroup", trav->name);
		return FALSE;
	}
	return TRUE;
}

static void copy_extra_attribute(zval *zv)
{
	sdlExtraAttributePtr new_attr;

	new_attr = emalloc(sizeof(sdlExtraAttribute));
	memcpy(new_attr, Z_PTR_P(zv), sizeof(sdlExtraAttribute));
	Z_PTR_P(zv) = new_attr;
	if (new_attr->ns) {
		new_attr->ns = estrdup(new_attr->ns);
	}
	if (new_attr->val) {
		new_attr->val = estrdup(new_attr->val);
	}
}

static void* schema_find_by_ref(HashTable *ht, char *ref)
{
	void *tmp;

	if ((tmp = zend_hash_str_find_ptr(ht, ref, strlen(ref))) != NULL) {
		return tmp;
	} else {
		ref = strrchr(ref, ':');
		if (ref) {
			if ((tmp = zend_hash_str_find_ptr(ht, ref, strlen(ref))) != NULL) {
				return tmp;
			}
		}
	}
	return NULL;
}

static bool schema_attribute_fixup(sdlCtx *ctx, sdlAttributePtr attr)
{
	sdlAttributePtr tmp;

	if (attr->ref != NULL) {
		if (ctx->attributes != NULL) {
			tmp = (sdlAttributePtr)schema_find_by_ref(ctx->attributes, attr->ref);
			if (tmp) {
				if (zend_hash_index_find_ptr(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)tmp) != NULL) {
					soap_throw_error("Parsing Schema: recursive attribute 'ref' attribute '%s'", attr->ref);
					return false;
				}
				zend_hash_index_add_ptr(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)tmp, tmp);
				if (!schema_attribute_fixup(ctx, tmp)) {
					return false;
				}
				zend_hash_index_del(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)tmp);
				if (tmp->name != NULL && attr->name == NULL) {
					attr->name = estrdup(tmp->name);
				}
				if (tmp->namens != NULL && attr->namens == NULL) {
					attr->namens = estrdup(tmp->namens);
				}
				if (tmp->def != NULL && attr->def == NULL) {
					attr->def = estrdup(tmp->def);
				}
				if (tmp->fixed != NULL && attr->fixed == NULL) {
					attr->fixed = estrdup(tmp->fixed);
				}
				if (attr->form == XSD_FORM_DEFAULT) {
					attr->form = tmp->form;
				}
				if (attr->use == XSD_USE_DEFAULT) {
					attr->use  = tmp->use;
				}
				if (tmp->extraAttributes != NULL) {
					attr->extraAttributes = emalloc(sizeof(HashTable));
					zend_hash_init(attr->extraAttributes, zend_hash_num_elements(tmp->extraAttributes), NULL, delete_extra_attribute, 0);
					zend_hash_copy(attr->extraAttributes, tmp->extraAttributes, copy_extra_attribute);
				}
				attr->encode = tmp->encode;
			}
		}
		if (attr->name == NULL && attr->ref != NULL) {
			char *name = strrchr(attr->ref, ':');
			if (name) {
				attr->name = estrdup(name+1);
			} else{
				attr->name = estrdup(attr->ref);
			}
		}
		efree(attr->ref);
		attr->ref = NULL;
	}
	return true;
}

static bool schema_check_depth(unsigned int depth)
{
	if (depth > SOAP_MAX_XML_DEPTH) {
		soap_throw_error("Parsing Schema: nesting level too deep");
		return false;
	}
	return true;
}

static unsigned int schema_type_depth(sdlCtx *ctx, sdlTypePtr type)
{
	zval *depth = zend_hash_index_find(&ctx->typeDepths, (zend_ulong)(uintptr_t)type);

	return depth ? Z_LVAL_P(depth) : 0;
}

static bool schema_attributegroup_fixup(sdlCtx *ctx, sdlAttributePtr attr, HashTable *ht)
{
	sdlTypePtr tmp;
	sdlAttributePtr tmp_attr;

	if (!schema_check_depth(++ctx->fixupDepth)) {
		return false;
	}
	if (attr->ref != NULL) {
		if (ctx->attributeGroups != NULL) {
			tmp = (sdlTypePtr)schema_find_by_ref(ctx->attributeGroups, attr->ref);
			if (tmp) {
				if (zend_hash_index_find_ptr(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)tmp) != NULL) {
					soap_throw_error("Parsing Schema: recursive attributeGroup 'ref' attribute '%s'", attr->ref);
					return false;
				}
				zend_hash_index_add_ptr(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)tmp, tmp);
				if (tmp->attributes) {
					zend_hash_internal_pointer_reset(tmp->attributes);
					while ((tmp_attr = zend_hash_get_current_data_ptr(tmp->attributes)) != NULL) {
						zend_string *key;
						zend_ulong index;
						zend_hash_key_type status = zend_hash_get_current_key(tmp->attributes, &key, &index);
						if (status == HASH_KEY_IS_STRING) {
							sdlAttributePtr newAttr;

							if (!schema_attribute_fixup(ctx, tmp_attr)) {
								return false;
							}

							newAttr = emalloc(sizeof(sdlAttribute));
							memcpy(newAttr, tmp_attr, sizeof(sdlAttribute));
							if (newAttr->def) {newAttr->def = estrdup(newAttr->def);}
							if (newAttr->fixed) {newAttr->fixed = estrdup(newAttr->fixed);}
							if (newAttr->namens) {newAttr->namens = estrdup(newAttr->namens);}
							if (newAttr->name) {newAttr->name = estrdup(newAttr->name);}
							if (newAttr->extraAttributes) {
								HashTable *ht = emalloc(sizeof(HashTable));
								zend_hash_init(ht, zend_hash_num_elements(newAttr->extraAttributes), NULL, delete_extra_attribute, 0);
								zend_hash_copy(ht, newAttr->extraAttributes, copy_extra_attribute);
								newAttr->extraAttributes = ht;
							}

							zend_hash_add_ptr(ht, key, newAttr);

							zend_hash_move_forward(tmp->attributes);
						} else {
							ZEND_ASSERT(status == HASH_KEY_IS_LONG);
							if (!schema_attributegroup_fixup(ctx, tmp_attr, ht)) {
								return false;
							}
							zend_hash_index_del(tmp->attributes, index);
						}
					}
				}
				zend_hash_index_del(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)tmp);
			}
		}
		efree(attr->ref);
		attr->ref = NULL;
	}
	ctx->fixupDepth--;
	return true;
}

static unsigned int schema_content_model_fixup(sdlCtx *ctx, sdlContentModelPtr model)
{
	unsigned int depth = 0;

	if (!schema_check_depth(++ctx->fixupDepth)) {
		return 0;
	}
	switch (model->kind) {
		case XSD_CONTENT_GROUP_REF: {
			sdlTypePtr tmp;

			if (ctx->sdl->groups && (tmp = zend_hash_str_find_ptr(ctx->sdl->groups, model->u.group_ref, strlen(model->u.group_ref))) != NULL) {
				if (zend_hash_index_find_ptr(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)tmp) != NULL) {
					soap_throw_error("Parsing Schema: recursive group 'ref' attribute '%s'", model->u.group_ref);
					return 0;
				}
				if (!schema_type_fixup(ctx, tmp)) {
					return 0;
				}
				efree(model->u.group_ref);
				model->kind = XSD_CONTENT_GROUP;
				model->u.group = tmp;
			} else {
				soap_throw_error("Parsing Schema: unresolved group 'ref' attribute '%s'", model->u.group_ref);
				return 0;
			}
		}
		ZEND_FALLTHROUGH;
		case XSD_CONTENT_GROUP:
			depth = schema_type_depth(ctx, model->u.group);
			break;
		case XSD_CONTENT_CHOICE: {
			if (model->max_occurs != 1) {
				sdlContentModelPtr tmp;

				ZEND_HASH_FOREACH_PTR(model->u.content, tmp) {
					tmp->min_occurs = 0;
					tmp->max_occurs = model->max_occurs;
				} ZEND_HASH_FOREACH_END();

				model->kind = XSD_CONTENT_ALL;
				model->min_occurs = 1;
				model->max_occurs = 1;
			}
		}
		ZEND_FALLTHROUGH;
		case XSD_CONTENT_SEQUENCE:
		case XSD_CONTENT_ALL: {
			sdlContentModelPtr tmp;

			ZEND_HASH_FOREACH_PTR(model->u.content, tmp) {
				unsigned int tmp_depth = schema_content_model_fixup(ctx, tmp);

				if (!tmp_depth) {
					return 0;
				}
				depth = MAX(depth, tmp_depth);
			} ZEND_HASH_FOREACH_END();
			break;
		}
		default:
			break;
	}
	ctx->fixupDepth--;
	if (!schema_check_depth(++depth)) {
		return 0;
	}
	return depth;
}

static bool schema_type_fixup(sdlCtx *ctx, sdlTypePtr type)
{
	sdlTypePtr tmp;
	sdlAttributePtr attr;

	if (!schema_check_depth(++ctx->fixupDepth)) {
		return false;
	}
	zend_hash_index_add_ptr(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)type, type);

	if (type->ref != NULL) {
		if (ctx->sdl->elements != NULL) {
			tmp = (sdlTypePtr)schema_find_by_ref(ctx->sdl->elements, type->ref);
			if (tmp) {
				type->kind = tmp->kind;
				type->encode = tmp->encode;
				if (tmp->nillable) {
				  type->nillable = 1;
				}
				if (tmp->fixed) {
				  type->fixed = estrdup(tmp->fixed);
				}
				if (tmp->def) {
				  type->def = estrdup(tmp->def);
				}
				type->form = tmp->form;
			} else if (strcmp(type->ref, XSD_NAMESPACE ":schema") == 0) {
				type->encode = get_conversion(XSD_ANYXML);
			} else {
				soap_throw_error("Parsing Schema: unresolved element 'ref' attribute '%s'", type->ref);
				return false;
			}
		}
		efree(type->ref);
		type->ref = NULL;
	}
	if (type->elements) {
		ZEND_HASH_FOREACH_PTR(type->elements, tmp) {
			if (!schema_type_fixup(ctx, tmp)) {
				return false;
			}
		} ZEND_HASH_FOREACH_END();
	}
	if (type->model) {
		zval depth;
		unsigned int model_depth = schema_content_model_fixup(ctx, type->model);

		if (!model_depth) {
			return false;
		}
		ZVAL_LONG(&depth, model_depth);
		zend_hash_index_update(&ctx->typeDepths, (zend_ulong)(uintptr_t)type, &depth);
	}
	if (type->attributes) {
		HashPosition pos;
		zend_hash_internal_pointer_reset_ex(type->attributes, &pos);

		while ((attr = zend_hash_get_current_data_ptr_ex(type->attributes, &pos)) != NULL) {
			zend_string *str_key;
			zend_ulong index;

			if (zend_hash_get_current_key_ex(type->attributes, &str_key, &index, &pos) == HASH_KEY_IS_STRING) {
				if (!schema_attribute_fixup(ctx, attr)) {
					return false;
				}
				zend_result result = zend_hash_move_forward_ex(type->attributes, &pos);
				ZEND_ASSERT(result == SUCCESS);
			} else {
				if (!schema_attributegroup_fixup(ctx, attr, type->attributes)) {
					return false;
				}
				zend_result result = zend_hash_index_del(type->attributes, index);
				ZEND_ASSERT(result == SUCCESS);
			}
		}
	}
	zend_hash_index_del(&ctx->fixupInProgress, (zend_ulong)(uintptr_t)type);
	ctx->fixupDepth--;
	return true;
}

static bool schema_pass2_fixup(sdlCtx *ctx)
{
	sdlPtr sdl = ctx->sdl;
	sdlAttributePtr attr;
	sdlTypePtr type;

	if (ctx->attributes) {
		ZEND_HASH_FOREACH_PTR(ctx->attributes, attr) {
			if (!schema_attribute_fixup(ctx, attr)) {
				return false;
			}
		} ZEND_HASH_FOREACH_END();
	}
	if (ctx->attributeGroups) {
		ZEND_HASH_MAP_FOREACH_PTR(ctx->attributeGroups, type) {
			if (!schema_type_fixup(ctx, type)) {
				return false;
			}
		} ZEND_HASH_FOREACH_END();
	}
	if (sdl->elements) {
		ZEND_HASH_MAP_FOREACH_PTR(sdl->elements, type) {
			if (!schema_type_fixup(ctx, type)) {
				return false;
			}
		} ZEND_HASH_FOREACH_END();
	}
	if (sdl->groups) {
		ZEND_HASH_MAP_FOREACH_PTR(sdl->groups, type) {
			if (!schema_type_fixup(ctx, type)) {
				return false;
			}
		} ZEND_HASH_FOREACH_END();
	}
	if (sdl->types) {
		ZEND_HASH_FOREACH_PTR(sdl->types, type) {
			if (!schema_type_fixup(ctx, type)) {
				return false;
			}
		} ZEND_HASH_FOREACH_END();
	}
	return true;
}

bool schema_pass2(sdlCtx *ctx)
{
	bool result;

	zend_hash_init(&ctx->fixupInProgress, 0, NULL, NULL, 0);
	zend_hash_init(&ctx->typeDepths, 0, NULL, NULL, 0);
	result = schema_pass2_fixup(ctx);
	zend_hash_destroy(&ctx->fixupInProgress);
	zend_hash_destroy(&ctx->typeDepths);
	schema_free_ctx(ctx);

	return result;
}

/* Frees the parts of the context that only load_schema() and schema_pass2() use. */
void schema_free_ctx(sdlCtx *ctx)
{
	if (ctx->attributes) {
		zend_hash_destroy(ctx->attributes);
		efree(ctx->attributes);
		ctx->attributes = NULL;
	}
	if (ctx->attributeGroups) {
		zend_hash_destroy(ctx->attributeGroups);
		efree(ctx->attributeGroups);
		ctx->attributeGroups = NULL;
	}
}

void delete_model(zval *zv)
{
	sdlContentModelPtr tmp = Z_PTR_P(zv);
	switch (tmp->kind) {
		case XSD_CONTENT_ELEMENT:
		case XSD_CONTENT_GROUP:
			break;
		case XSD_CONTENT_SEQUENCE:
		case XSD_CONTENT_ALL:
		case XSD_CONTENT_CHOICE:
			zend_hash_destroy(tmp->u.content);
			efree(tmp->u.content);
			break;
		case XSD_CONTENT_GROUP_REF:
			efree(tmp->u.group_ref);
			break;
		default:
			break;
	}
	efree(tmp);
}

static void delete_model_persistent_int(sdlContentModelPtr tmp)
{
	switch (tmp->kind) {
		case XSD_CONTENT_ELEMENT:
		case XSD_CONTENT_GROUP:
			break;
		case XSD_CONTENT_SEQUENCE:
		case XSD_CONTENT_ALL:
		case XSD_CONTENT_CHOICE:
			zend_hash_destroy(tmp->u.content);
			free(tmp->u.content);
			break;
		case XSD_CONTENT_GROUP_REF:
			free(tmp->u.group_ref);
			break;
		default:
			break;
	}
	free(tmp);
}

void delete_model_persistent(zval *zv)
{
	delete_model_persistent_int(Z_PTR_P(zv));
}

void delete_type(zval *zv)
{
	sdlTypePtr type = Z_PTR_P(zv);

	if (type->name) {
		efree(type->name);
	}
	if (type->namens) {
		efree(type->namens);
	}
	if (type->def) {
		efree(type->def);
	}
	if (type->fixed) {
		efree(type->fixed);
	}
	if (type->ref) {
		/* Only set when parsing failed before schema_pass2() resolved it */
		efree(type->ref);
	}
	if (type->elements) {
		zend_hash_destroy(type->elements);
		efree(type->elements);
	}
	if (type->attributes) {
		zend_hash_destroy(type->attributes);
		efree(type->attributes);
	}
	if (type->model) {
		zval zv;
		ZVAL_PTR(&zv, type->model);
		delete_model(&zv);
	}
	if (type->restrictions) {
		delete_restriction_var_int(type->restrictions->minExclusive);
		delete_restriction_var_int(type->restrictions->minInclusive);
		delete_restriction_var_int(type->restrictions->maxExclusive);
		delete_restriction_var_int(type->restrictions->maxInclusive);
		delete_restriction_var_int(type->restrictions->totalDigits);
		delete_restriction_var_int(type->restrictions->fractionDigits);
		delete_restriction_var_int(type->restrictions->length);
		delete_restriction_var_int(type->restrictions->minLength);
		delete_restriction_var_int(type->restrictions->maxLength);
		delete_restriction_var_char_int(type->restrictions->whiteSpace);
		delete_restriction_var_char_int(type->restrictions->pattern);
		if (type->restrictions->enumeration) {
			zend_hash_destroy(type->restrictions->enumeration);
			efree(type->restrictions->enumeration);
		}
		efree(type->restrictions);
	}
	efree(type);
}

void delete_type_persistent(zval *zv)
{
	sdlTypePtr type = Z_PTR_P(zv);
	if (type->name) {
		free(type->name);
	}
	if (type->namens) {
		free(type->namens);
	}
	if (type->def) {
		free(type->def);
	}
	if (type->fixed) {
		free(type->fixed);
	}
	if (type->elements) {
		zend_hash_destroy(type->elements);
		free(type->elements);
	}
	if (type->attributes) {
		zend_hash_destroy(type->attributes);
		free(type->attributes);
	}
	if (type->model) {
		delete_model_persistent_int(type->model);
	}
	if (type->restrictions) {
		delete_restriction_var_int_persistent(type->restrictions->minExclusive);
		delete_restriction_var_int_persistent(type->restrictions->minInclusive);
		delete_restriction_var_int_persistent(type->restrictions->maxExclusive);
		delete_restriction_var_int_persistent(type->restrictions->maxInclusive);
		delete_restriction_var_int_persistent(type->restrictions->totalDigits);
		delete_restriction_var_int_persistent(type->restrictions->fractionDigits);
		delete_restriction_var_int_persistent(type->restrictions->length);
		delete_restriction_var_int_persistent(type->restrictions->minLength);
		delete_restriction_var_int_persistent(type->restrictions->maxLength);
		delete_restriction_var_char_persistent_int(type->restrictions->whiteSpace);
		delete_restriction_var_char_persistent_int(type->restrictions->pattern);
		if (type->restrictions->enumeration) {
			zend_hash_destroy(type->restrictions->enumeration);
			free(type->restrictions->enumeration);
		}
		free(type->restrictions);
	}
	free(type);
}

void delete_extra_attribute(zval *zv)
{
	sdlExtraAttributePtr attr = Z_PTR_P(zv);

	if (attr->ns) {
		efree(attr->ns);
	}
	if (attr->val) {
		efree(attr->val);
	}
	efree(attr);
}

void delete_extra_attribute_persistent(zval *zv)
{
	sdlExtraAttributePtr attr = Z_PTR_P(zv);

	if (attr->ns) {
		free(attr->ns);
	}
	if (attr->val) {
		free(attr->val);
	}
	free(attr);
}

void delete_attribute(zval *zv)
{
	sdlAttributePtr attr = Z_PTR_P(zv);

	if (attr->def) {
		efree(attr->def);
	}
	if (attr->fixed) {
		efree(attr->fixed);
	}
	if (attr->name) {
		efree(attr->name);
	}
	if (attr->namens) {
		efree(attr->namens);
	}
	if (attr->ref) {
		efree(attr->ref);
	}
	if (attr->extraAttributes) {
		zend_hash_destroy(attr->extraAttributes);
		efree(attr->extraAttributes);
	}
	efree(attr);
}

void delete_attribute_persistent(zval *zv)
{
	sdlAttributePtr attr = Z_PTR_P(zv);

	if (attr->def) {
		free(attr->def);
	}
	if (attr->fixed) {
		free(attr->fixed);
	}
	if (attr->name) {
		free(attr->name);
	}
	if (attr->namens) {
		free(attr->namens);
	}
	if (attr->ref) {
		free(attr->ref);
	}
	if (attr->extraAttributes) {
		zend_hash_destroy(attr->extraAttributes);
		free(attr->extraAttributes);
	}
	free(attr);
}

void delete_restriction_var_int(sdlRestrictionIntPtr ptr)
{
	if (ptr) {
		efree(ptr);
	}
}

void delete_restriction_var_int_persistent(sdlRestrictionIntPtr ptr)
{
	if (ptr) {
		free(ptr);
	}
}

void delete_restriction_var_char_int(sdlRestrictionCharPtr ptr)
{
	if (ptr) {
		if (ptr->value) {
			efree(ptr->value);
		}
		efree(ptr);
	}
}

void delete_restriction_var_char(zval *zv)
{
	delete_restriction_var_char_int(Z_PTR_P(zv));
}

void delete_restriction_var_char_persistent_int(sdlRestrictionCharPtr ptr)
{
	if (ptr) {
		if (ptr->value) {
			free(ptr->value);
		}
		free(ptr);
	}
}

void delete_restriction_var_char_persistent(zval *zv)
{
	delete_restriction_var_char_persistent_int(Z_PTR_P(zv));
}
