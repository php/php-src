--TEST--
IntlDatePatternGenerator: invalid locale is rejected
--EXTENSIONS--
intl
--FILE--
<?php
try {
    new IntlDatePatternGenerator('aaaaaaaaaaaa');
} catch (IntlException $e) {
    echo $e->getMessage(), "\n";
}

var_dump(IntlDatePatternGenerator::create('aaaaaaaaaaaa'));
?>
--EXPECT--
IntlDatePatternGenerator::__construct(): Invalid locale: U_ILLEGAL_ARGUMENT_ERROR
NULL
