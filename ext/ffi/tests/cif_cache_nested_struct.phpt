--TEST--
FFI: nested structs passed by value use a correctly sized libffi descriptor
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
$ffi = FFI::cdef(<<<HEADER
struct S {
    struct { struct { int a, b, c; } p; int q; } m;
    struct { int d, e; } y;
};
int ffi_nested_struct_sum(struct S s);
HEADER);

$s = $ffi->new("struct S");
$s->m->p->a = 1;
$s->m->p->b = 2;
$s->m->p->c = 3;
$s->m->q = 4;
$s->y->d = 5;
$s->y->e = 6;
var_dump($ffi->ffi_nested_struct_sum($s));
var_dump($ffi->ffi_nested_struct_sum($s));
?>
--EXPECT--
int(21)
int(21)
