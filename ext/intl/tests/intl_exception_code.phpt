--TEST--
IntlException carries the ICU error code
--EXTENSIONS--
intl
--INI--
intl.use_exceptions=On
--FILE--
<?php

function check(callable $fn): void {
    try {
        $fn();
        echo "no exception", PHP_EOL;
    } catch (IntlException $e) {
        var_dump($e->getCode() === intl_get_error_code());
        echo intl_error_name($e->getCode()), PHP_EOL;
    }
}

// Error set by a method
$mf = new MessageFormatter('en_US', '{foo,number,percent}');
check(fn() => $mf->format(["foo" => 7, -1 => "bar"]));

// Error set by a constructor
check(fn() => new MessageFormatter('en_US', '{0,nonsense}'));

// Error thrown directly by the rule based break iterator constructor
try {
    new IntlRuleBasedBreakIterator('[[:L:]');
} catch (IntlException $e) {
    var_dump($e->getCode() !== 0 && $e->getCode() === intl_get_error_code());
}

// Same, from rules that are not valid UTF-8
try {
    new IntlRuleBasedBreakIterator("\xFF");
} catch (IntlException $e) {
    var_dump($e->getCode() !== 0 && $e->getCode() === intl_get_error_code());
}

// Same, from compiled rules
try {
    new IntlRuleBasedBreakIterator('not compiled rules', true);
} catch (IntlException $e) {
    var_dump($e->getCode() !== 0 && $e->getCode() === intl_get_error_code());
}

// Constructor failure reported without an exception, then thrown by the caller
ini_set('intl.use_exceptions', 0);
try {
    intlgregcal_create_instance(new DateTimeZone('+24:00'));
} catch (IntlException $e) {
    echo intl_error_name($e->getCode()), PHP_EOL;
}
?>
--EXPECTF--
bool(true)
U_ILLEGAL_ARGUMENT_ERROR
bool(true)
U_ILLEGAL_ARGUMENT_ERROR
bool(true)
bool(true)
bool(true)

Deprecated: Function intlgregcal_create_instance() is deprecated since 8.4, %s
U_ILLEGAL_ARGUMENT_ERROR
