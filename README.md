
![loading](https://github.com/gruppe-adler/GRAD-On-The-Fly/assets/50139270/eedc179b-ee1e-47c6-a5ab-7206e55699d1)

<p align="center">
    <a href="https://github.com/gruppe-adler/GRAD-On-The-Fly/releases/latest">
        <img src="https://img.shields.io/badge/Version-0.2.0-blue.svg?style=flat-square" alt="GRAD On The Fly Version">
    </a>
    <a href="https://www.bistudio.com/community/licenses/arma-public-license-share-alike">
        <img src="https://img.shields.io/badge/License-APL-red.svg?style=flat-square" alt="GRAD On The Fly License">
    </a>
</p>

# On The Fly

## Summary

On The Fly is a simple, dynamic TvT scenario for Arma Reforger, in which OPFOR has to defend a metal barrel while BLUFOR has to capture it. Currently only US vs USSR on Everon are available.

## Dependencies

* [COALITION Lobby](https://reforger.armaplatform.com/workshop/69EA43E490A50DBE)
* [Shop System](https://reforger.armaplatform.com/workshop/5D2D1436D1FA5A13-ShopSystem)

## Recommended Mods

* [Coalition Squad Interface](https://reforger.armaplatform.com/workshop/5B0D1E4380971EBD-CoalitionSquadInterface)

## Game Flow

1. Players are distributed 2:3 between OPFOR and BLUFOR in the lobby. Whoever takes the company commander slot is the commander of their side.
2. The OPFOR phase starts right after the lobby, there is no safe start. The map of the OPFOR commander opens automatically and they choose a starting position on the map: click on a position, then confirm it with ENTER (gamepad: Y). All OPFOR players see the marker of the commander while they choose.
3. OPFOR players are teleported to their chosen location, can move the barrel around and can start setting up their defenses
4. The map of the BLUFOR commander opens and they choose a starting position on the map that is outside a specific radius around the OPFOR position (shown on map). It works the same way, with BLUFOR watching.
5. BLUFOR players are teleported to their chosen location and can start attacking - the game begins and the round clock of 60 minutes starts
6. When the round is decided, everybody watches a replay of the round on the map before the end screen appears

### Joining in progress

* Whoever joins during the round is offered the open slots and spawns where their side has started. Players who already have a slot can't change it anymore once the game has begun, except with the help of an admin.
* Whoever joins during the replay sees it from the point the others are at.
* Dead players who reconnect stay dead.

Slotting, briefing, spectator and end screen are handled by the COALITION Lobby.

## Win Conditions

To capture the barrel, a BLUFOR player has to use the barrel action "start smoke". The barrel will start smoking. If an OPFOR player uses the barrel action "stop smoke" then the timer resets.

### OPFOR wins when
* all BLUFOR players are eliminated OR
* the time is up (60 minutes, `Time Limit Minutes` of the `COA_Gamemode` in the world)

### BLUFOR wins when
* all OPFOR players are eliminated OR
* the barrel is captured

## Equipment

Everybody has binoculars. Both BLUFOR and OPFOR commander receive money at the start of the game. The buy menu can be opened on the barrel for OPFOR and on the flag for BLUFOR.

Both sides can buy weapons, ammunition, grenades and smoke grenades. OPFOR can buy fortifications, mines and an 82 mm mortar with ammunition. BLUFOR can buy vehicles, e.g. an M1025 HMMWV with M2HB.

## Links

* [Arma Reforger Workshop](https://reforger.armaplatform.com/workshop/5EE0938694A39CFB-GRADOnTheFly)
* [GitHub](https://github.com/gruppe-adler/GRAD-On-The-Fly)
* [Discord](https://discord.com/invite/ZDqp45q)
* [Website](https://gruppe-adler.de/home)
* [Forum](https://forum.gruppe-adler.de)
* [German manual](https://docs.google.com/document/d/1FSpiU-pYJ450AN3pfVhC7-Jnc-KTcV0rTnz6Wrbcw9Y/edit?usp=sharing)

## License
GRAD On The Fly is licensed under the ([APL](https://www.bohemia.net/community/licenses/arma-public-license)).
