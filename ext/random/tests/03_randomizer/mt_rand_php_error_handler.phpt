--TEST--
mt_srand(): MT_RAND_PHP correctly initializes when error handler seeds the global Mt19937
--FILE--
<?php

set_error_handler(function (int $errno, string $errstr): bool {
    // The MT_RAND_PHP constant is deprecated as well.
    if ($errstr === 'The MT_RAND_PHP variant of Mt19937 is deprecated') {
        mt_rand();
    }
    return true;
});

mt_srand(1, MT_RAND_PHP);
var_dump(mt_rand());

?>
--EXPECTF--
int(1244335972)
