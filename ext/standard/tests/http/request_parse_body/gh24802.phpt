--TEST--
GH-24802: Prevent request_parse_body() recursion
--INI--
display_errors=0
max_input_nesting_level=1
--ENV--
REQUEST_METHOD=PUT
--POST_RAW--
Content-Type: multipart/form-data; boundary=----X
------X
Content-Disposition: form-data; name="a[x][x]"

val
------X--
--FILE--
<?php
set_error_handler(function ($no, $str) {
    static $done = false;
    if (!$done) {
        $done = true;
        try {
            request_parse_body();
        } catch (Throwable $e) {
            echo 'nested: ', get_class($e), ': ', $e->getMessage(), "\n";
        }
    }
    return true;
});

[$_POST, $_FILES] = request_parse_body();
echo "outer done\n";
var_dump($_POST, $_FILES);
?>
--EXPECT--
nested: Error: Cannot call request_parse_body() recursively
outer done
array(0) {
}
array(0) {
}
