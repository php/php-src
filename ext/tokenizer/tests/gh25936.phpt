--TEST--
GH-25936 (token_get_all() reports the wrong line for the data after __halt_compiler()?> and a newline)
--EXTENSIONS--
tokenizer
--CREDITS--
lacatoire
--FILE--
<?php
$code = "<?php __halt_compiler()?>\nabc";
$tokens = token_get_all($code);
var_dump(end($tokens)[2]);
$tokens = token_get_all($code, TOKEN_PARSE);
var_dump(end($tokens)[2]);
$tokens = PhpToken::tokenize($code);
var_dump(end($tokens)->line);
?>
--EXPECT--
int(2)
int(2)
int(2)
