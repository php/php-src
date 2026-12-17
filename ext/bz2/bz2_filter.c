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
   | Authors: Sara Golemon (pollita@php.net)                              |
   +----------------------------------------------------------------------+
*/

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "php.h"
#include "php_bz2.h"

/* {{{ data structure */

C23_ENUM(strm_status, uint8_t) {
	PHP_BZ2_UNINITIALIZED,
	PHP_BZ2_RUNNING,
	PHP_BZ2_FINISHED
};

typedef struct _php_bz2_filter_data {
	bz_stream strm;
	char *inbuf;
	char *outbuf;
	size_t inbuf_len;
	size_t outbuf_len;
	size_t max_output;
	size_t total_output;

	bool persistent;
	bool expect_concatenated : 1; /* Decompress option */
	bool small_footprint : 1;     /* Decompress option */
	bool is_flushed : 1;          /* only for compression */
	strm_status status;           /* Decompress option */

	/* Configuration for reset - immutable */
	int blockSize100k;  /* compress only */
	int workFactor;     /* compress only */
} php_bz2_filter_data;

/* }}} */

/* {{{ Memory management wrappers */

static void *php_bz2_alloc(void *opaque, int items, int size)
{
	return safe_pemalloc(items, size, 0, ((php_bz2_filter_data*)opaque)->persistent);
}

static void php_bz2_free(void *opaque, void *address)
{
	pefree(address, ((php_bz2_filter_data*)opaque)->persistent);
}
/* }}} */

/* {{{ bzip2.decompress filter implementation */

static php_stream_filter_status_t php_bz2_decompress_filter(
	php_stream *stream,
	php_stream_filter *thisfilter,
	php_stream_bucket_brigade *buckets_in,
	php_stream_bucket_brigade *buckets_out,
	size_t *bytes_consumed,
	int flags
	)
{
	php_bz2_filter_data *data;
	php_stream_bucket *bucket;
	size_t consumed = 0;
	int status;
	php_stream_filter_status_t exit_status = PSFS_FEED_ME;
	bz_stream *streamp;

	if (!Z_PTR(thisfilter->abstract)) {
		/* Should never happen */
		return PSFS_ERR_FATAL;
	}

	data = (php_bz2_filter_data *)Z_PTR(thisfilter->abstract);
	streamp = &(data->strm);

	while (buckets_in->head) {
		size_t bin = 0, desired;

		bucket = php_stream_bucket_make_writeable(buckets_in->head);
		while (bin < bucket->buflen) {
			/* Output is unbounded relative to the input. */
			if (ZEND_HAS_OOM()) {
				break;
			}
			if (data->status == PHP_BZ2_UNINITIALIZED) {
				status = BZ2_bzDecompressInit(streamp, 0, data->small_footprint);

				if (BZ_OK != status) {
					php_stream_bucket_delref(bucket);
					return PSFS_ERR_FATAL;
				}

				data->status = PHP_BZ2_RUNNING;
			}

			if (data->status != PHP_BZ2_RUNNING) {
				consumed += bucket->buflen;
				break;
			}

			desired = bucket->buflen - bin;
			if (desired > data->inbuf_len) {
				desired = data->inbuf_len;
			}
			memcpy(data->strm.next_in, bucket->buf + bin, desired);
			data->strm.avail_in = desired;

			status = BZ2_bzDecompress(&(data->strm));

			if (status == BZ_STREAM_END) {
				BZ2_bzDecompressEnd(&(data->strm));
				if (data->expect_concatenated) {
					data->status = PHP_BZ2_UNINITIALIZED;
				} else {
					data->status = PHP_BZ2_FINISHED;
				}
			} else if (status != BZ_OK) {
				/* Something bad happened */
				php_stream_bucket_delref(bucket);
				/* The filter can be called again after an error. */
				data->strm.next_in = data->inbuf;
				data->strm.avail_in = 0;
				/* Last: an error handler may close the stream and free data. */
				php_error_docref(NULL, E_NOTICE, "bzip2 decompression failed");
				return PSFS_ERR_FATAL;
			}
			desired -= data->strm.avail_in; /* desired becomes what we consumed this round through */
			data->strm.next_in = data->inbuf;
			data->strm.avail_in = 0;
			consumed += desired;
			bin += desired;

			if (data->strm.avail_out < data->outbuf_len) {
				php_stream_bucket *out_bucket;
				size_t bucketlen = data->outbuf_len - data->strm.avail_out;
				data->total_output += bucketlen;
				if (data->max_output && data->total_output > data->max_output) {
					php_stream_bucket_delref(bucket);
					php_error_docref(NULL, E_NOTICE, "bzip2.decompress: decompressed output exceeded max_output");
					return PSFS_ERR_FATAL;
				}
				out_bucket = php_stream_bucket_new(stream, estrndup(data->outbuf, bucketlen), bucketlen, 1, 0);
				php_stream_bucket_append(buckets_out, out_bucket);
				data->strm.avail_out = data->outbuf_len;
				data->strm.next_out = data->outbuf;
				exit_status = PSFS_PASS_ON;
			} else if (status == BZ_STREAM_END && data->strm.avail_out >= data->outbuf_len) {
				/* no more data to decompress, and nothing was spat out */
				php_stream_bucket_delref(bucket);
				return PSFS_PASS_ON;
			}
		}

		php_stream_bucket_delref(bucket);
	}

	if ((data->status == PHP_BZ2_RUNNING) && (flags & PSFS_FLAG_FLUSH_CLOSE)) {
		/* Spit it out! */
		status = BZ_OK;
		while (status == BZ_OK && !ZEND_HAS_OOM()) {
			status = BZ2_bzDecompress(&(data->strm));
			if (data->strm.avail_out < data->outbuf_len) {
				size_t bucketlen = data->outbuf_len - data->strm.avail_out;

				data->total_output += bucketlen;
				if (data->max_output && data->total_output > data->max_output) {
					php_error_docref(NULL, E_NOTICE, "bzip2.decompress: decompressed output exceeded max_output");
					return PSFS_ERR_FATAL;
				}
				bucket = php_stream_bucket_new(stream, estrndup(data->outbuf, bucketlen), bucketlen, 1, 0);
				php_stream_bucket_append(buckets_out, bucket);
				data->strm.avail_out = data->outbuf_len;
				data->strm.next_out = data->outbuf;
				exit_status = PSFS_PASS_ON;
			} else if (status == BZ_OK) {
				break;
			}
		}
	}

	if (bytes_consumed) {
		*bytes_consumed = consumed;
	}

	return exit_status;
}

static zend_result php_bz2_decompress_seek(
	php_stream *stream,
	php_stream_filter *thisfilter,
	zend_off_t offset,
	int whence
	)
{
	if (!Z_PTR(thisfilter->abstract)) {
		return FAILURE;
	}

	php_bz2_filter_data *data = Z_PTR(thisfilter->abstract);

	/* End current decompression if running */
	if (data->status == PHP_BZ2_RUNNING) {
		BZ2_bzDecompressEnd(&(data->strm));
	}

	/* Reset stream state */
	data->strm.next_in = data->inbuf;
	data->strm.avail_in = 0;
	data->strm.next_out = data->outbuf;
	data->strm.avail_out = data->outbuf_len;
	data->status = PHP_BZ2_UNINITIALIZED;
	data->total_output = 0;

	/* Note: We don't reinitialize here - it will be done on first use in the filter function */

	return SUCCESS;
}

static void php_bz2_decompress_dtor(php_stream_filter *thisfilter)
{
	if (thisfilter && Z_PTR(thisfilter->abstract)) {
		php_bz2_filter_data *data = Z_PTR(thisfilter->abstract);
		if (data->status == PHP_BZ2_RUNNING) {
			BZ2_bzDecompressEnd(&(data->strm));
		}
		pefree(data->inbuf, data->persistent);
		pefree(data->outbuf, data->persistent);
		pefree(data, data->persistent);
	}
}

static const php_stream_filter_ops php_bz2_decompress_ops = {
	php_bz2_decompress_filter,
	php_bz2_decompress_seek,
	php_bz2_decompress_dtor,
	"bzip2.decompress"
};
/* }}} */

/* {{{ bzip2.compress filter implementation */

static php_stream_filter_status_t php_bz2_compress_filter(
	php_stream *stream,
	php_stream_filter *thisfilter,
	php_stream_bucket_brigade *buckets_in,
	php_stream_bucket_brigade *buckets_out,
	size_t *bytes_consumed,
	int flags
	)
{
	php_bz2_filter_data *data;
	php_stream_bucket *bucket;
	size_t consumed = 0;
	int status;
	php_stream_filter_status_t exit_status = PSFS_FEED_ME;

	if (!Z_PTR(thisfilter->abstract)) {
		/* Should never happen */
		return PSFS_ERR_FATAL;
	}

	data = (php_bz2_filter_data *)Z_PTR(thisfilter->abstract);

	while (buckets_in->head) {
		size_t bin = 0, desired;

		bucket = php_stream_bucket_make_writeable(buckets_in->head);

		while (bin < bucket->buflen) {
			int flush_mode;

			desired = bucket->buflen - bin;
			if (desired > data->inbuf_len) {
				desired = data->inbuf_len;
			}
			memcpy(data->strm.next_in, bucket->buf + bin, desired);
			data->strm.avail_in = desired;

			flush_mode = flags & PSFS_FLAG_FLUSH_CLOSE ? BZ_FINISH : (flags & PSFS_FLAG_FLUSH_INC ? BZ_FLUSH : BZ_RUN);
			data->is_flushed = flush_mode != BZ_RUN;
			status = BZ2_bzCompress(&(data->strm), flush_mode);
			if (status != BZ_RUN_OK && status != BZ_FLUSH_OK && status != BZ_FINISH_OK) {
				/* Something bad happened */
				php_stream_bucket_delref(bucket);
				return PSFS_ERR_FATAL;
			}
			desired -= data->strm.avail_in; /* desired becomes what we consumed this round through */
			data->strm.next_in = data->inbuf;
			data->strm.avail_in = 0;
			consumed += desired;
			bin += desired;

			if (data->strm.avail_out < data->outbuf_len) {
				php_stream_bucket *out_bucket;
				size_t bucketlen = data->outbuf_len - data->strm.avail_out;

				out_bucket = php_stream_bucket_new(stream, estrndup(data->outbuf, bucketlen), bucketlen, 1, 0);
				php_stream_bucket_append(buckets_out, out_bucket);
				data->strm.avail_out = data->outbuf_len;
				data->strm.next_out = data->outbuf;
				exit_status = PSFS_PASS_ON;
			}
		}
		php_stream_bucket_delref(bucket);
	}

	if (flags & PSFS_FLAG_FLUSH_CLOSE || ((flags & PSFS_FLAG_FLUSH_INC) && !data->is_flushed)) {
		/* Spit it out! */
		do  {
			status = BZ2_bzCompress(&(data->strm), (flags & PSFS_FLAG_FLUSH_CLOSE ? BZ_FINISH : BZ_FLUSH));
			data->is_flushed = 1;
			if (data->strm.avail_out < data->outbuf_len) {
				size_t bucketlen = data->outbuf_len - data->strm.avail_out;

				bucket = php_stream_bucket_new(stream, estrndup(data->outbuf, bucketlen), bucketlen, 1, 0);
				php_stream_bucket_append(buckets_out, bucket);
				data->strm.avail_out = data->outbuf_len;
				data->strm.next_out = data->outbuf;
				exit_status = PSFS_PASS_ON;
			}
		} while (status == (flags & PSFS_FLAG_FLUSH_CLOSE ? BZ_FINISH_OK : BZ_FLUSH_OK));
	}

	if (bytes_consumed) {
		*bytes_consumed = consumed;
	}
	return exit_status;
}

static zend_result php_bz2_compress_seek(
	php_stream *stream,
	php_stream_filter *thisfilter,
	zend_off_t offset,
	int whence
	)
{
	int status;

	if (!Z_PTR(thisfilter->abstract)) {
		return FAILURE;
	}

	php_bz2_filter_data *data = Z_PTR(thisfilter->abstract);

	/* End current compression */
	BZ2_bzCompressEnd(&(data->strm));

	/* Reset stream state */
	data->strm.next_in = data->inbuf;
	data->strm.avail_in = 0;
	data->strm.next_out = data->outbuf;
	data->strm.avail_out = data->outbuf_len;
	data->is_flushed = 1;

	/* Reinitialize compression with saved configuration */
	status = BZ2_bzCompressInit(&(data->strm), data->blockSize100k, 0, data->workFactor);
	if (status != BZ_OK) {
		php_error_docref(NULL, E_WARNING, "bzip2.compress: failed to reset compression state");
		return FAILURE;
	}

	return SUCCESS;
}

static void php_bz2_compress_dtor(php_stream_filter *thisfilter)
{
	if (Z_PTR(thisfilter->abstract)) {
		php_bz2_filter_data *data = Z_PTR(thisfilter->abstract);
		BZ2_bzCompressEnd(&(data->strm));
		pefree(data->inbuf, data->persistent);
		pefree(data->outbuf, data->persistent);
		pefree(data, data->persistent);
	}
}

static const php_stream_filter_ops php_bz2_compress_ops = {
	php_bz2_compress_filter,
	php_bz2_compress_seek,
	php_bz2_compress_dtor,
	"bzip2.compress"
};

/* }}} */

static php_bz2_filter_data *php_bz2_filter_data_new(bool persistent) {
	php_bz2_filter_data *data = pecalloc(1, sizeof(php_bz2_filter_data), persistent);
	/* Circular reference */
	data->strm.opaque = (void *) data;

	data->strm.bzalloc = php_bz2_alloc;
	data->strm.bzfree = php_bz2_free;
	data->persistent = persistent;
	data->strm.avail_out = data->outbuf_len = data->inbuf_len = 2048;
	data->strm.next_in = data->inbuf = (char *) pemalloc(data->inbuf_len, persistent);
	data->strm.avail_in = 0;
	data->strm.next_out = data->outbuf = (char *) pemalloc(data->outbuf_len, persistent);
	return data;
}

static php_stream_filter *php_bz2_decompress_filter_create(zval *filter_params, bool persistent) {
	php_stream_filter_seekable_t write_seekable = PSFS_SEEKABLE_ALWAYS;
	bool small_footprint = false;
	bool expect_concatenated = false;
	size_t max_output = 0;

	if (filter_params) {
		if (UNEXPECTED(
			Z_TYPE_P(filter_params) != IS_TRUE
			&& Z_TYPE_P(filter_params) != IS_FALSE
			&& Z_TYPE_P(filter_params) != IS_ARRAY
			&& Z_TYPE_P(filter_params) != IS_OBJECT
		)) {
			php_error_docref("filters.compression", E_WARNING,
				"Filter parameters for bzip2.decompress filter must be of type array|object|bool, %s given",
				zend_zval_type_name(filter_params)
			);
			return NULL;
		}
		if (Z_TYPE_P(filter_params) == IS_OBJECT) {
			php_error_docref("filters.compression", E_DEPRECATED,
				"Passing an object for filter parameters for bzip2.decompress is deprecated, call get_object_vars() first instead");
			if (UNEXPECTED(EG(exception))) {
				return NULL;
			}
		}

		if (Z_TYPE_P(filter_params) == IS_TRUE || Z_TYPE_P(filter_params) == IS_FALSE) {
			small_footprint = Z_TYPE_P(filter_params) == IS_TRUE;
		} else {
			ZEND_ASSERT(Z_TYPE_P(filter_params) == IS_ARRAY || Z_TYPE_P(filter_params) == IS_OBJECT);

			const HashTable *filter_params_ht = HASH_OF(filter_params);
			/* TODO: convert php_stream_filter_parse_write_seek_mode() to take HashTable */
			if (php_stream_filter_parse_write_seek_mode(filter_params, &write_seekable) == FAILURE) {
				return NULL;
			}

			const zval *concatenated = zend_hash_str_find_ind(filter_params_ht, ZEND_STRL("concatenated"));
			if (concatenated) {
				expect_concatenated = zend_is_true(concatenated);
			}

			const zval *small = zend_hash_str_find_ind(filter_params_ht, ZEND_STRL("small"));
			if (small) {
				small_footprint = zend_is_true(small);
			}

			const zval *max_output_zv = zend_hash_str_find_ind(filter_params_ht, ZEND_STRL("max_output"));
			if (max_output_zv) {
				bool failed = false;
				zend_long max_output_long = zval_try_get_long(max_output_zv, &failed);
				if (UNEXPECTED(failed)) {
					php_error_docref("filters.compression", E_WARNING, "Max output parameter must be of type int, %s given", zend_zval_type_name(max_output_zv));
					return NULL;
				} else if (max_output_long <= 0) {
					php_error_docref("filters.compression", E_WARNING, "Max output must be greater than 0, " ZEND_LONG_FMT " given", max_output_long);
					return NULL;
				}
				max_output = (size_t) max_output_long;
			}
		}
	}

	php_bz2_filter_data *data = php_bz2_filter_data_new(persistent);
	/* Save configuration for reset */
	data->small_footprint = small_footprint;
	data->expect_concatenated = expect_concatenated;
	data->max_output = max_output;
	data->status = PHP_BZ2_UNINITIALIZED;

	return php_stream_filter_alloc(&php_bz2_decompress_ops, data, persistent, PSFS_SEEKABLE_START, write_seekable);
}

static php_stream_filter *php_bz2_compress_filter_create(zval *filter_params, bool persistent) {
	php_stream_filter_seekable_t write_seekable = PSFS_SEEKABLE_ALWAYS;
	int blockSize100k = PHP_BZ2_FILTER_DEFAULT_BLOCKSIZE;
	int workFactor = PHP_BZ2_FILTER_DEFAULT_WORKFACTOR;

	if (filter_params) {
		if (UNEXPECTED(Z_TYPE_P(filter_params) != IS_ARRAY && Z_TYPE_P(filter_params) != IS_OBJECT)) {
			php_error_docref("filters.compression", E_WARNING,
				"Filter parameters for bzip2.compress filter must be of type array|object, %s given",
				zend_zval_type_name(filter_params)
			);
			return NULL;
		}
		if (Z_TYPE_P(filter_params) == IS_OBJECT) {
			php_error_docref("filters.compression", E_DEPRECATED,
				"Passing an object for filter parameters for bzip2.compress is deprecated, call get_object_vars() first instead");
			if (UNEXPECTED(EG(exception))) {
				return NULL;
			}
		}

		const HashTable *filter_params_ht = HASH_OF(filter_params);
		/* TODO: convert php_stream_filter_parse_write_seek_mode() to take HashTable */
		if (php_stream_filter_parse_write_seek_mode(filter_params, &write_seekable) == FAILURE) {
			return NULL;
		}

		const zval *blocks_zv = zend_hash_str_find_ind(filter_params_ht, ZEND_STRL("blocks"));
		if (blocks_zv) {
			ZEND_ASSERT(Z_TYPE_P(blocks_zv) != IS_INDIRECT);
			bool failed = false;
			/* How much memory to allocate (1 - 9) x 100kb */
			zend_long blocks = zval_try_get_long(blocks_zv, &failed);
			if (UNEXPECTED(failed)) {
				php_error_docref("filters.compression", E_WARNING, "Number of blocks parameter must be of type int, %s given", zend_zval_type_name(blocks_zv));
				return NULL;
			} else if (blocks < 1 || blocks > 9) {
				php_error_docref("filters.compression", E_WARNING, "Number of blocks to allocate must be between 1 and 9, " ZEND_LONG_FMT " given", blocks);
				return NULL;
			} else {
				blockSize100k = (int) blocks;
			}
		}

		const zval *work_zv = zend_hash_str_find_ind(filter_params_ht, ZEND_STRL("work"));
		if (work_zv) {
			ZEND_ASSERT(Z_TYPE_P(work_zv) != IS_INDIRECT);
			bool failed = false;
			/* Work Factor (0 - 250) */
			zend_long work = zval_try_get_long(work_zv, &failed);
			if (UNEXPECTED(failed)) {
				php_error_docref("filters.compression", E_WARNING, "Work factor parameter must be of type int, %s given", zend_zval_type_name(work_zv));
				return NULL;
			} else if (work < 0 || work > 250) {
				php_error_docref("filters.compression", E_WARNING, "Work factor must be between 0 and 250, " ZEND_LONG_FMT " given", work);
				return NULL;
			} else {
				workFactor = (int) work;
			}
		}
	}

	php_bz2_filter_data *data = php_bz2_filter_data_new(persistent);
	/* Save configuration for reset */
	data->blockSize100k = blockSize100k;
	data->workFactor = workFactor;

	int status = BZ2_bzCompressInit(&(data->strm), blockSize100k, 0, workFactor);
	if (UNEXPECTED(status != BZ_OK)) {
		/* Unspecified (probably strm) error, let stream-filter error do its own whining */
		pefree(data->strm.next_in, persistent);
		pefree(data->strm.next_out, persistent);
		pefree(data, persistent);
		return NULL;
	}
	data->is_flushed = true;

	return php_stream_filter_alloc(&php_bz2_compress_ops, data, persistent, PSFS_SEEKABLE_START, write_seekable);
}

/* {{{ bzip2.* common factory */
static php_stream_filter *php_bz2_filter_create(const char *filtername, zval *filterparams, bool persistent)
{
	if (strcasecmp(filtername, "bzip2.decompress") == 0) {
		return php_bz2_decompress_filter_create(filterparams, persistent);
	} else if (strcasecmp(filtername, "bzip2.compress") == 0) {
		return php_bz2_compress_filter_create(filterparams, persistent);
	} else {
		return NULL;
	}
}

const php_stream_filter_factory php_bz2_filter_factory = {
	php_bz2_filter_create
};
/* }}} */
