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
   | Authors: Stanislav Malyshev <stas@zend.com>                          |
   +----------------------------------------------------------------------+
 */

#include <unicode/unum.h>
#include <unicode/timezone.h>

#include "msgformat_class.h"
#include "php_intl.h"
#include "msgformat_data.h"

BEGIN_EXTERN_C()
#include "msgformat_arginfo.h"
END_EXTERN_C()

#include <zend_exceptions.h>

zend_class_entry *MessageFormatter_ce_ptr = nullptr;
static zend_object_handlers MessageFormatter_handlers;

/*
 * Auxiliary functions needed by objects of 'MessageFormatter' class
 */

/* {{{ MessageFormatter_objects_free */
static void MessageFormatter_object_free( zend_object *object )
{
	MessageFormatter_object* mfo = php_intl_messageformatter_fetch_object(object);

	zend_object_std_dtor( &mfo->zo );

	msgformat_data_free( &mfo->mf_data );
}
/* }}} */

/* {{{ MessageFormatter_object_create */
static zend_object *MessageFormatter_object_create(zend_class_entry *ce)
{
	MessageFormatter_object*     intern;

	intern = reinterpret_cast<MessageFormatter_object *>(zend_object_alloc(sizeof(MessageFormatter_object), ce));
	msgformat_data_init( &intern->mf_data );
	zend_object_std_init( &intern->zo, ce );
	object_properties_init(&intern->zo, ce);

	return &intern->zo;
}
/* }}} */

/* {{{ MessageFormatter_object_clone */
static zend_object *MessageFormatter_object_clone(zend_object *object)
{
	const MessageFormatter_object     *mfo = php_intl_messageformatter_fetch_object(object);
	zend_object             *new_obj = MessageFormatter_ce_ptr->create_object(object->ce);
	MessageFormatter_object *new_mfo = php_intl_messageformatter_fetch_object(new_obj);

	if (mfo->mf_data.orig_format != nullptr) {
		new_mfo->mf_data.orig_format = estrndup(mfo->mf_data.orig_format, mfo->mf_data.orig_format_len);
		new_mfo->mf_data.orig_format_len = mfo->mf_data.orig_format_len;
	}
	new_mfo->mf_data.tz_set = mfo->mf_data.tz_set;
	if (mfo->mf_data.tz != nullptr) {
		new_mfo->mf_data.tz = mfo->mf_data.tz->clone();
		if (UNEXPECTED(new_mfo->mf_data.tz == nullptr)) {
			zend_throw_error(nullptr, "Failed to clone MessageFormatter");
			return new_obj;
		}
	}
	new_mfo->mf_data.tz_explicit = mfo->mf_data.tz_explicit;

	/* clone formatter object */
	if (MSG_FORMAT_OBJECT(mfo) != nullptr) {
		MSG_FORMAT_OBJECT(new_mfo) = static_cast<MessageFormat *>(MSG_FORMAT_OBJECT(mfo)->clone());

		if (MSG_FORMAT_OBJECT(new_mfo) == nullptr) {
			zend_throw_error(nullptr, "Failed to clone MessageFormatter");
		}
	} else {
		zend_throw_error(nullptr, "Cannot clone uninitialized MessageFormatter");
	}

	/* __clone() must see a complete object, and it may release the original one */
	zend_objects_clone_members(&new_mfo->zo, &mfo->zo);

	return new_obj;
}
/* }}} */

/*
 * 'MessageFormatter' class registration structures & functions
 */

/* {{{ msgformat_register_class
 * Initialize 'MessageFormatter' class
 */
void msgformat_register_class( void )
{
	/* Create and register 'MessageFormatter' class. */
	MessageFormatter_ce_ptr = register_class_MessageFormatter();
	MessageFormatter_ce_ptr->create_object = MessageFormatter_object_create;
	MessageFormatter_ce_ptr->default_object_handlers = &MessageFormatter_handlers;

	memcpy(&MessageFormatter_handlers, &std_object_handlers,
		sizeof MessageFormatter_handlers);
	MessageFormatter_handlers.offset = offsetof(MessageFormatter_object, zo);
	MessageFormatter_handlers.clone_obj = MessageFormatter_object_clone;
	MessageFormatter_handlers.free_obj = MessageFormatter_object_free;
}
/* }}} */
