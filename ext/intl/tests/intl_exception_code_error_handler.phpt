--TEST--
IntlException keeps the ICU error code when an error handler calls intl
--EXTENSIONS--
intl
--INI--
intl.use_exceptions=On
--FILE--
<?php

ini_set('intl.error_level', E_WARNING);
set_error_handler(function (int $errno, string $errstr): bool {
    // Resets the global intl error
    Normalizer::normalize('abc');
    return true;
});

$mf = new MessageFormatter('en_US', '{foo,number,percent}');
try {
    $mf->format(["foo" => 7, -1 => "bar"]);
} catch (IntlException $e) {
    echo intl_error_name($e->getCode()), PHP_EOL;
}
?>
--EXPECTF--
Deprecated: ini_set(): Using a value different than 0 for intl.error_level is deprecated%s in %s on line %d
U_ILLEGAL_ARGUMENT_ERROR
