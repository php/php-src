--TEST--
transliterator_transliterate() leaks the transliterator on error paths
--EXTENSIONS--
intl
--FILE--
<?php
var_dump(transliterator_transliterate('Hex-Any', '\uD800'));
echo intl_get_error_message(), PHP_EOL;

class ChildTransliterator extends Transliterator {}

$t = (new ReflectionClass(ChildTransliterator::class))->newInstanceWithoutConstructor();
try {
    transliterator_transliterate($t, 'a');
} catch (Error $e) {
    echo $e::class, ': ', $e->getMessage(), PHP_EOL;
}
?>
--EXPECT--
bool(false)
transliterator_transliterate(): Error converting value to UTF-8: U_INVALID_CHAR_FOUND
Error: Found unconstructed transliterator
