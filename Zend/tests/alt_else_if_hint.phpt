--TEST--
Suggest elseif for else if in the alternative if syntax
--FILE--
<?php
foreach ([
    'if (false): else if (true): endif;',
    "if (false): elseif (false): else /* comment */\nIF (true): endif;",
    'if (false): else echo 1; endif;',
    'if (false): elseif (true) if (true): endif;',
] as $code) {
    try {
        eval($code);
    } catch (ParseError $e) {
        echo $e->getLine(), ': ', $e->getMessage(), "\n";
    }
}

if (false) {} else if (true) { echo "braces\n"; }
if (false): elseif (true): echo "elseif\n"; endif;
if (false): else: if (true): echo "nested\n"; endif; endif;
?>
--EXPECT--
1: syntax error, unexpected token "if", expecting ":". Use "elseif" in the alternative syntax instead of "else if".
2: syntax error, unexpected token "if", expecting ":". Use "elseif" in the alternative syntax instead of "else if".
1: syntax error, unexpected token "echo", expecting ":"
1: syntax error, unexpected token "if", expecting ":"
braces
elseif
nested
