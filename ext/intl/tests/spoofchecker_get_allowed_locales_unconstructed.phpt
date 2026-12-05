--TEST--
Spoofchecker::getAllowedLocales() rejects an unconstructed object
--EXTENSIONS--
intl
--FILE--
<?php
$checker = new class extends Spoofchecker {
    public function __construct() {}
};

try {
    $checker->getAllowedLocales();
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
Found unconstructed Spoofchecker
