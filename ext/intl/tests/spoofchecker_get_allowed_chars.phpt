--TEST--
Spoofchecker::getAllowedChars() exports a reusable UnicodeSet pattern
--EXTENSIONS--
intl
--FILE--
<?php
$checker = new Spoofchecker();
var_dump($checker->getAllowedChars());

$copy = new Spoofchecker();
$copy->setChecks(Spoofchecker::CHAR_LIMIT);

$checker->setAllowedChars('[]');
var_dump($checker->getAllowedChars());

$checker->setAllowedChars('[a-c{ch}]');
var_dump($checker->getAllowedChars());

$checker->setAllowedChars('[\uD800]');
var_dump($checker->getAllowedChars());

$checker->setAllowedChars('[[A-C]&[:upper:]]', Spoofchecker::IGNORE_SPACE | Spoofchecker::CASE_INSENSITIVE);
$copy->setAllowedChars($checker->getAllowedChars());
var_dump($copy->isSuspicious('aC'), $copy->isSuspicious('d'));

$checker->setAllowedLocales('ru');
$pattern = $checker->getAllowedChars();
unset($checker);
$copy->setAllowedChars($pattern);
var_dump($copy->isSuspicious("\u{0416}"), $copy->isSuspicious("\u{03A9}"));

$unconstructed = new class extends Spoofchecker {
    public function __construct() {}
};
try {
    $unconstructed->getAllowedChars();
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
string(19) "[\u0000-\U0010FFFF]"
string(2) "[]"
string(9) "[a-c{ch}]"
string(8) "[\uD800]"
bool(false)
bool(true)
bool(false)
bool(true)
Found unconstructed Spoofchecker
