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
?>
--EXPECT--
IntlDatePatternGenerator::__construct(): Invalid locale
