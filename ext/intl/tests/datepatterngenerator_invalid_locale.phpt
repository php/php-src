--TEST--
IntlDatePatternGenerator: invalid locale is rejected instead of crashing
--EXTENSIONS--
intl
--FILE--
<?php
try {
    new IntlDatePatternGenerator('aaaaaaaaaaaa');
    echo "no exception\n";
} catch (IntlException $e) {
    if (str_contains($e->getMessage(), 'Invalid locale')) {
        echo "invalid locale rejected\n";
    } else {
        echo "unexpected message: ", $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
invalid locale rejected
