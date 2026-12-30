--TEST--
token_get_all() does not discard exit() called by an output handler
--CREDITS--
devnexen
--EXTENSIONS--
tokenizer
--INI--
display_errors=1
html_errors=0
--FILE--
<?php

ob_start(function (string $buffer) {
    static $exited = false;
    if (!$exited) {
        $exited = true;
        exit();
    }
    return $buffer;
}, 1);

/* The octal escape sequence warning is displayed while tokenizing, which
 * calls the output handler. */
token_get_all('<?php "\400";');

echo 'Not reached', PHP_EOL;

?>
--EXPECTF--
Warning: Octal escape sequence overflow \400 is greater than \377 in %s on line %d
