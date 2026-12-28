--TEST--
php_strip_whitespace() clears tokenizer errors
--FILE--
<?php

file_put_contents(__DIR__ . '/php_strip_whitespace_clears_parse_error.inc', '<?php /* never closed');

var_dump(php_strip_whitespace(__DIR__ . '/php_strip_whitespace_clears_parse_error.inc'));

?>
--CLEAN--
<?php

@unlink(__DIR__ . '/php_strip_whitespace_clears_parse_error.inc');

?>
--EXPECT--
string(6) "<?php "
