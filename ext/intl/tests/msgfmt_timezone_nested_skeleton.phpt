--TEST--
MessageFormatter: date skeletons, top level and nested, use PHP's default time zone
--EXTENSIONS--
intl
--SKIPIF--
<?php
if (str_contains(MessageFormatter::formatMessage('en', '{0, time, ::Hm}', [0]), '::')) {
    die('skip this ICU does not support date skeletons in MessageFormat');
}
?>
--INI--
date.timezone=Asia/Tokyo
--ENV--
TZ=UTC
--FILE--
<?php
$d = new DateTimeImmutable('2023-03-27 10:00:00', new DateTimeZone('UTC'));

foreach ([
    '{d, time, ::Hm}' => ['d' => $d],
    '{s, select, other{{d, time, ::Hm}}}' => ['d' => $d, 's' => 'x'],
    '{n, plural, other{{d, time, ::Hm}}}' => ['d' => $d, 'n' => 1],
] as $pattern => $args) {
    echo $pattern, ': ', MessageFormatter::formatMessage('en', $pattern, $args), "\n";
}
?>
--EXPECT--
{d, time, ::Hm}: 19:00
{s, select, other{{d, time, ::Hm}}}: 19:00
{n, plural, other{{d, time, ::Hm}}}: 19:00
