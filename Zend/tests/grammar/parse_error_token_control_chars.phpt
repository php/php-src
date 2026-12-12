--TEST--
Escape control characters in unexpected tokens in parse errors
--FILE--
<?php

foreach (["a\0b", "a\r\nb\tc", "é\\a\x01\x7fb", str_repeat("a", 29) . "\0bcde"] as $string) {
    try {
        eval("readonly '$string' Foo {}");
    } catch (ParseError $e) {
        echo $e->getMessage(), "\n";
    }
}

?>
--EXPECT--
syntax error, unexpected single-quoted string "a\x00b", expecting "abstract" or "final" or "readonly" or "class"
syntax error, unexpected single-quoted string "a\r\nb\tc", expecting "abstract" or "final" or "readonly" or "class"
syntax error, unexpected single-quoted string "é\a\x01\x7Fb", expecting "abstract" or "final" or "readonly" or "class"
syntax error, unexpected single-quoted string "aaaaaaaaaaaaaaaaaaaaaaaaaaaaa\x00...", expecting "abstract" or "final" or "readonly" or "class"
