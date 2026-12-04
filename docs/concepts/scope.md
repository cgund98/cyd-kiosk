# Scope

The kiosk exists to answer a narrow question: what does someone want to see at a
glance, on a display that costs very little and sits in one place all day?

That framing sets what the project is and what it is not.

## What it shows

A screen of small utilities. Each one is something you would otherwise pick up a
phone to check:

- A calendar, so the day's events are visible without unlocking anything.
- Home Assistant controls, so lights and scenes are one tap away.
- Other utilities you add, as long as they fit the display and the intent.

The set is meant to be chosen per install, not fixed. TODO: describe how a user
picks which utilities appear and how a new one is added.

## What it leaves out

- General web browsing or arbitrary app hosting. The display is small and the
  device is cheap; both limit what is worth showing.
- A dashboard builder. The utilities are a short, known list, not a canvas.
- Anything that needs a keyboard or fine pointer input.

## Why a CYD

The CYD is cheap and has a screen, a touch panel, and Wi-Fi in one board. That
combination makes a dedicated glanceable display affordable enough to leave on a
shelf. The trade-offs are the usual ones for a small MCU: limited memory, a low
resolution panel, and no expectation of the performance a phone or tablet would
give. TODO: confirm the exact board and display used.
