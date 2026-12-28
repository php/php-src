--TEST--
setcookie() and setrawcookie() must not send the cookie when converting an option throws
--CGI--
--FILE--
<?php

ob_start();

class ThrowingString {
    public function __toString(): string {
        throw new Exception('__toString() called');
    }
}

foreach (['setcookie', 'setrawcookie'] as $function) {
    foreach (['path', 'domain', 'samesite'] as $option) {
        try {
            $function('name', 'value', [$option => new ThrowingString, 'secure' => true]);
        } catch (Exception $e) {
            echo $function, '() ', $option, ': ', $e->getMessage(), "\n";
        }
    }
}

// The options after the one that throws are not converted
try {
    setcookie('name', 'value', ['path' => new ThrowingString, 'domain' => new ThrowingString]);
} catch (Exception $e) {
    var_dump($e->getPrevious());
}

// Exception thrown by an error handler
set_error_handler(function (int $errno, string $message) {
    throw new Exception($message);
});
foreach (['expires' => new stdClass, 'path' => []] as $option => $value) {
    try {
        setcookie('name', 'value', [$option => $value]);
    } catch (Exception $e) {
        echo $option, ': ', $e->getMessage(), "\n";
    }
}

var_dump(headers_list());
?>
--EXPECTF--
setcookie() path: __toString() called
setcookie() domain: __toString() called
setcookie() samesite: __toString() called
setrawcookie() path: __toString() called
setrawcookie() domain: __toString() called
setrawcookie() samesite: __toString() called
NULL
expires: Object of class stdClass could not be converted to int
path: Array to string conversion
array(1) {
  [0]=>
  string(%d) "X-Powered-By: PHP/%s"
}
