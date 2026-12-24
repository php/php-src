--TEST--
str_replace() with up to and more than 16 matches, with and without gaps
--FILE--
<?php
function gaps(int $n): string {
    $s = '';
    for ($i = 0; $i < $n; $i++) {
        $s .= chr(ord('a') + $i % 26) . 'ab';
    }
    return $s . '.';
}

$cases = [
    'gaps 1' => gaps(1),
    'gaps 2' => gaps(2),
    'gaps 15' => gaps(15),
    'gaps 16' => gaps(16),
    'gaps 17' => gaps(17),
    'gaps 40' => gaps(40),
    'adjacent 16' => str_repeat('ab', 16),
    'adjacent 17' => str_repeat('ab', 17),
    'adjacent 40' => str_repeat('ab', 40),
    '16 with gaps, then adjacent' => gaps(16) . str_repeat('ab', 5) . '-',
    '16 adjacent, then gaps' => str_repeat('ab', 16) . gaps(4),
    'overlapping' => str_repeat('a', 35),
];

foreach ($cases as $name => $subject) {
    $search = $name === 'overlapping' ? 'aa' : 'ab';
    foreach (['XYZ', '', 'Q'] as $replace) {
        $result = str_replace($search, $replace, $subject, $count);
        echo $name, ' -> "', $replace, '": ', $count, ' "', $result, "\"\n";
    }
}

$result = str_replace(['ab', 'XYZ'], ['XYZ', '#'], gaps(20), $count);
echo 'array: ', $count, ' "', $result, "\"\n";
?>
--EXPECT--
gaps 1 -> "XYZ": 1 "aXYZ."
gaps 1 -> "": 1 "a."
gaps 1 -> "Q": 1 "aQ."
gaps 2 -> "XYZ": 2 "aXYZbXYZ."
gaps 2 -> "": 2 "ab."
gaps 2 -> "Q": 2 "aQbQ."
gaps 15 -> "XYZ": 15 "aXYZbXYZcXYZdXYZeXYZfXYZgXYZhXYZiXYZjXYZkXYZlXYZmXYZnXYZoXYZ."
gaps 15 -> "": 15 "abcdefghijklmno."
gaps 15 -> "Q": 15 "aQbQcQdQeQfQgQhQiQjQkQlQmQnQoQ."
gaps 16 -> "XYZ": 16 "aXYZbXYZcXYZdXYZeXYZfXYZgXYZhXYZiXYZjXYZkXYZlXYZmXYZnXYZoXYZpXYZ."
gaps 16 -> "": 16 "abcdefghijklmnop."
gaps 16 -> "Q": 16 "aQbQcQdQeQfQgQhQiQjQkQlQmQnQoQpQ."
gaps 17 -> "XYZ": 17 "aXYZbXYZcXYZdXYZeXYZfXYZgXYZhXYZiXYZjXYZkXYZlXYZmXYZnXYZoXYZpXYZqXYZ."
gaps 17 -> "": 17 "abcdefghijklmnopq."
gaps 17 -> "Q": 17 "aQbQcQdQeQfQgQhQiQjQkQlQmQnQoQpQqQ."
gaps 40 -> "XYZ": 40 "aXYZbXYZcXYZdXYZeXYZfXYZgXYZhXYZiXYZjXYZkXYZlXYZmXYZnXYZoXYZpXYZqXYZrXYZsXYZtXYZuXYZvXYZwXYZxXYZyXYZzXYZaXYZbXYZcXYZdXYZeXYZfXYZgXYZhXYZiXYZjXYZkXYZlXYZmXYZnXYZ."
gaps 40 -> "": 40 "abcdefghijklmnopqrstuvwxyzabcdefghijklmn."
gaps 40 -> "Q": 40 "aQbQcQdQeQfQgQhQiQjQkQlQmQnQoQpQqQrQsQtQuQvQwQxQyQzQaQbQcQdQeQfQgQhQiQjQkQlQmQnQ."
adjacent 16 -> "XYZ": 16 "XYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZ"
adjacent 16 -> "": 16 ""
adjacent 16 -> "Q": 16 "QQQQQQQQQQQQQQQQ"
adjacent 17 -> "XYZ": 17 "XYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZ"
adjacent 17 -> "": 17 ""
adjacent 17 -> "Q": 17 "QQQQQQQQQQQQQQQQQ"
adjacent 40 -> "XYZ": 40 "XYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZ"
adjacent 40 -> "": 40 ""
adjacent 40 -> "Q": 40 "QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ"
16 with gaps, then adjacent -> "XYZ": 21 "aXYZbXYZcXYZdXYZeXYZfXYZgXYZhXYZiXYZjXYZkXYZlXYZmXYZnXYZoXYZpXYZ.XYZXYZXYZXYZXYZ-"
16 with gaps, then adjacent -> "": 21 "abcdefghijklmnop.-"
16 with gaps, then adjacent -> "Q": 21 "aQbQcQdQeQfQgQhQiQjQkQlQmQnQoQpQ.QQQQQ-"
16 adjacent, then gaps -> "XYZ": 20 "XYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZaXYZbXYZcXYZdXYZ."
16 adjacent, then gaps -> "": 20 "abcd."
16 adjacent, then gaps -> "Q": 20 "QQQQQQQQQQQQQQQQaQbQcQdQ."
overlapping -> "XYZ": 17 "XYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZXYZa"
overlapping -> "": 17 "a"
overlapping -> "Q": 17 "QQQQQQQQQQQQQQQQQa"
array: 40 "a#b#c#d#e#f#g#h#i#j#k#l#m#n#o#p#q#r#s#t#."
