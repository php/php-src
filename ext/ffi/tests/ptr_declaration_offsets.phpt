--TEST--
Mixed pointer declarators keep distinct field types and offsets
--EXTENSIONS--
ffi
--FILE--
<?php
$ffi = FFI::cdef(<<<EOF
    struct MyStruct {
        uint8_t** a, *b, c;
    };
EOF);

$t = $ffi->type('struct MyStruct');
var_dump($t->getStructFieldOffset('a'));
var_dump($t->getStructFieldOffset('b') === PHP_INT_SIZE);
var_dump($t->getStructFieldOffset('c') === 2 * PHP_INT_SIZE);
var_dump($t->getStructFieldType('a')->getKind() === FFI\CType::TYPE_POINTER);
var_dump($t->getStructFieldType('b')->getKind() === FFI\CType::TYPE_POINTER);
var_dump($t->getStructFieldType('c')->getSize() === 1);

$s = $ffi->new('struct MyStruct');
$one = $ffi->new('uint8_t');
$one->cdata = 1;
$s->c = $one;
var_dump($s->c);
?>
--EXPECT--
int(0)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
int(1)
