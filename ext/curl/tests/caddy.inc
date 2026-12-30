<?php

function caddy_url(string $path = ''): string {
    return (getenv('PHP_CURL_CADDY_URL') ?: 'https://localhost') . $path;
}
