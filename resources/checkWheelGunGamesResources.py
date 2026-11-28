#!/usr/bin/python3

import os
import xml.etree.ElementTree as ET


def xml2systemsArrays(path):
    res = dict()
    tree = ET.parse(path)
    root = tree.getroot()

    for nodesystem in root.findall(".//system"):
        system = nodesystem.get("id")
        if system in res:
            raise Exception("duplicated system found")
        res[system] = []
        for nodegame in nodesystem:
            res[system].append(nodegame.get("id"))
    return res


def checkSystemGames(system, games):
    success = True
    for x in range(len(games)):  # for each game, we check it is not a part of the next ones
        for y in range(x + 1, len(games)):
            if games[x] in games[y]:
                if games[x] == games[y]:
                    print(f"system {system} failed : duplicated game {games[x]}")
                    success = False
                else:
                    if system not in ["arcade"]:  # arcade has exact matching, no need to sort them
                        print(f"system {system} failed : game {games[y]} should be before game {games[x]} in the list")
                        success = False
    return success


hasError = False

for file in [os.path.join(os.path.dirname(__file__), "gamesdb.xml")]:
    systems = xml2systemsArrays(file)
    for system in systems:
        if not checkSystemGames(system, systems[system]):
            hasError = True

if hasError:
    raise Exception("checking systems failed")
