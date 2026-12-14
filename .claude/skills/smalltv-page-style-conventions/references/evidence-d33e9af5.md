user: and yes at night if it's clear it's the moon icon
user: like the normal current condition page
assistant: you're right about day/night icons — I'll switch to using Open-Meteo's `is_day` field per hour instead of a clock guess, fetching it on both the daemon and device self-fetch paths.