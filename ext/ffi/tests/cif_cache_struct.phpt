--TEST--
FFI: struct-by-value calls reuse cached libffi struct types
--EXTENSIONS--
ffi
zend_test
--SKIPIF--
<?php
if (PHP_OS_FAMILY == 'Windows' && ((1 << 31) > 0)) die('xfail libffi doesn\'t properly support passing big structures by value on Windows/64');
?>
--INI--
ffi.enable=1
--FILE--
<?php
$header = <<<HEADER
    typedef struct bug80847_01 {
        uint64_t b;
        double c;
    } bug80847_01;

    typedef struct bug80847_02 {
        bug80847_01 a;
    } bug80847_02;

	bug80847_02 ffi_bug80847(bug80847_02 s);
HEADER;

$ffi = FFI::cdef($header);

$x = $ffi->new('bug80847_02');
$x->a->b = 1;
$x->a->c = 1.5;
$y = $ffi->ffi_bug80847($x);
var_dump($y->a->b, $y->a->c);

// Second call must reuse the cached CIF / struct ffi_type descriptors.
$x->a->b = 10;
$x->a->c = 2.5;
$z = $ffi->ffi_bug80847($x);
var_dump($z->a->b, $z->a->c);
?>
--EXPECT--
int(11)
float(-8.5)
int(20)
float(-7.5)
