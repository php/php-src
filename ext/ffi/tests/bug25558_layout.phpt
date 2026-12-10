--TEST--
GH-25558: struct with an enum field has C offsets, not a void libffi slot
--EXTENSIONS--
ffi
--INI--
ffi.enable=1
--FILE--
<?php

$ffi = FFI::cdef(<<<EOF
    typedef enum {
        RED = 0,
        GREEN = 1
    } color;

    typedef struct {
        char a;
        color b;
        char c;
    } test;
    EOF
);

$t = $ffi->type('test');
var_dump($t->getSize());
var_dump($t->getStructFieldOffset('a'));
var_dump($t->getStructFieldOffset('b'));
var_dump($t->getStructFieldOffset('c'));
var_dump($t->getStructFieldType('b')->getKind() === FFI\CType::TYPE_ENUM);

$s = $ffi->new('test');
$s->a = 2;
$s->b = $ffi->GREEN;
$s->c = 3;
var_dump($s->b);
$c = $s->c;
var_dump(is_string($c) ? ord($c) : (int)$c);
?>
--EXPECT--
int(12)
int(0)
int(4)
int(8)
bool(true)
int(1)
int(3)
