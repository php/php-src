--TEST--
Truncate unexpected token previews at NUL and line endings in parse errors
--FILE--
<?php

foreach (["\0", "\r", "\n"] as $separator) {
    try {
        eval("readonly 'a{$separator}b' Foo {}");
    } catch (ParseError $e) {
        echo $e->getMessage(), "\n";
    }
}

?>
--EXPECT--
syntax error, unexpected single-quoted string "a", expecting "abstract" or "final" or "readonly" or "class"
syntax error, unexpected single-quoted string "a", expecting "abstract" or "final" or "readonly" or "class"
syntax error, unexpected single-quoted string "a", expecting "abstract" or "final" or "readonly" or "class"
