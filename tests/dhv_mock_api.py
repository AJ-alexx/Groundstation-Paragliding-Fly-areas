"""Local stand-in for the DHV-XC flight list, for tests only.

It answers the request of the official web component @dhvde/widgets 1.1.4
(GET /xc//fli/flights?navpars=<json>&clubid=<id>) with invented fixture
flights in the field layout public clients of the service document. It proves
what the firmware's client does with such answers, not what the real service
answers today.
"""
import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

SORT = [{"field": "FlightDate", "dir": -1}, {"field": "BestTaskPoints", "dir": -1}]


def flight(number, date, points, club="Testverein Alpha e.V.", **changes):
    """One record with the many fields of a real answer; all values invented."""
    record = {
        "IDFlight": str(number), "FKGliderCategory": "1", "Category": "Gleitschirm",
        "FKCompetitionClass": "2", "FKCompetitionClassDesired": None,
        "CompetitionClass": "Standard", "FKLaunchtype": "1", "Launchtype": "Hangstart",
        "FKPilot": str(9000+number % 50), "FirstName": "Fixture", "LastName": "Pilot %d" % number,
        "Nationality": "DE", "FKFederation": "1", "ClubID": "999", "ClubName": club,
        "Glider": "Testschirm 3 M", "FKGlider": "77", "FKGliderBrand": "5",
        "GliderBrand": "Testmarke", "GliderLogo": None, "FKGliderClassification": "2",
        "GliderClassification": "EN B", "FKSeason": "2026", "FlightDate": date,
        "UtcOffset": "2", "FlightStartTime": date+" 11:%02d:10" % (number % 60),
        "FlightEndTime": date+" 15:%02d:59" % (number % 60),
        "FlightDuration": str(14400+number % 60*10), "FirstLat": "49.9000", "FirstLng": "11.0000",
        "LastLat": "50.1000", "LastLng": "11.4000", "FlightMinLat": "49.9000",
        "FlightMaxLat": "50.2000", "FlightMinLng": "11.0000", "FlightMaxLng": "11.5000",
        "TakeoffCountry": "DE", "FKTakeoffWaypoint": "12345", "TakeoffWaypointOffset": "40",
        "TakeoffLocation": "Testtal, Testkreis, Testland", "TakeoffWaypointName": "Testberg",
        "FKClosestWaypoint": "12345", "ClosestWaypointOffset": "40", "LandingCountry": "DE",
        "FKLandingWaypoint": None, "LandingWaypointOffset": None, "LandingWaypointName": None,
        "LandingLocation": "Testdorf, Testkreis, Testland", "LinearDistance": "41234",
        "MaxLinearDistance": "45678", "ArcDistance": "52345", "FKBestTaskType": "3",
        "BestTaskType": "FAI Dreieck", "BestTaskTypeKey": "FAI_TRIANGLE",
        "BestTaskDistance": None if points is None else str(int(float(points)*600)),
        "BestTaskPoints": points,
        "BestTaskDuration": "12000", "MaxSpeed": "61.2", "GroundSpeed": "33.1",
        "BestTaskSpeed": "7.5", "TakeoffAltitude": "540", "MaxAltitude": "2210",
        "MinAltitude": "480", "ElevationGain": "1670", "MeanAltitudeDiff": "0.4",
        "MaxClimb": "4.2", "MinClimb": "-3.9", "CommentsEnabled": "1", "CountComments": "0",
        "HasPhotos": "0", "IsBigSmileCandidate": "0", "GRecordStatus": "1",
        "StatisticsValid": "1", "IsNew": "0", "IgcFilename": "fixture-%d.igc" % number,
        "Dataversion": "3",
    }
    record.update(changes)
    return record


def day(date, count, first, top, club="Testverein Alpha e.V."):
    return [flight(first+i, date, "%.2f" % (top-i*7.25), club) for i in range(count)]


def fixtures():
    beta = "Testverein Beta e.V."
    clubs = {
        "101": day("2026-07-12", 13, 1000, 150) + day("2026-07-05", 4, 1100, 90),
        # One flight on the newest day, older ones across month and year ends.
        "102": day("2027-01-01", 1, 2000, 20, beta) + day("2026-12-31", 2, 2010, 80, beta) +
               day("2026-11-30", 1, 2020, 60, beta) + day("2026-02-28", 2, 2030, 70, beta) +
               day("2025-12-31", 3, 2040, 50, beta),
        "103": [],
        "150": day("2026-08-02", 75, 5000, 700) + day("2026-08-01", 10, 5100, 90),
        "151": day("2026-08-02", 25, 5200, 300) + day("2026-08-01", 8, 5300, 90),
        "154": day("2026-08-02", 15, 5400, 300),
        "160": day("2026-07-12", 7, 6000, 90),
        "164": [flight(6400+i, "2026-07-12", "%d.00" % (90-i), "Fremdverein %d" % i) for i in range(8)],
        "165": [flight(6500, "2026-07-12", None, BestTaskDistance=None, FlightDuration=None,
                       FlightEndTime=None, TakeoffWaypointName="", FirstName=None),
                flight(6501, "2026-07-12", "42.50")],
        "167": day("2026-07-12", 2, 6700, 30),
        "181": day("2026-07-12", 3, 8100, 30),
        "184": day("2026-07-12", 4, 8400, 30),
        "169": day("2026-07-12", 13, 1000, 150) + day("2026-07-05", 4, 1100, 90),
    }
    for count in (6, 7, 12, 13):
        clubs[str(100+count)] = day("2026-08-01", count, 3000+count*100, 200) + \
            day("2026-07-20", 2, 3900+count, 40)
    return clubs


class MockApi:
    """Serves the fixtures on 127.0.0.1 and records every request."""

    def __init__(self):
        self.clubs = fixtures()
        self.requests = []
        self.refreshes = {}
        api = self

        class Handler(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, *arguments):
                pass

            def do_GET(self):
                api.answer(self)

        self.server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.port = self.server.server_address[1]
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)

    def __enter__(self):
        self.thread.start()
        return self

    def __exit__(self, *arguments):
        self.server.shutdown()
        self.server.server_close()

    def send(self, handler, status, body, headers=(), chunked=False, pause=0.0):
        handler.send_response(status)
        handler.send_header("Content-Type", "application/json")
        handler.send_header("Connection", "close")
        for name, value in headers:
            handler.send_header(name, value)
        if chunked:
            handler.send_header("Transfer-Encoding", "chunked")
        else:
            handler.send_header("Content-Length", str(len(body)))
        handler.end_headers()
        handler.wfile.flush()
        time.sleep(pause)
        try:
            if chunked:
                for at in range(0, len(body), 4000):
                    part = body[at:at+4000]
                    handler.wfile.write(b"%x\r\n%s\r\n" % (len(part), part))
                handler.wfile.write(b"0\r\n\r\n")
            else:
                handler.wfile.write(body)
        except OSError:
            pass  # the client gave up, as it should for oversized or late answers
        handler.close_connection = True

    def answer(self, handler):
        url = urlsplit(handler.path)
        query = parse_qs(url.query, keep_blank_values=True)
        entry = {"path": url.path, "query": {key: value for key, value in query.items()},
                 "host": handler.headers.get("Host"), "agent": handler.headers.get("User-Agent"),
                 "accept": handler.headers.get("Accept"),
                 "secrets": [name for name in handler.headers
                             if name.lower() in ("cookie", "authorization", "x-csrf-token")]}
        self.requests.append(entry)
        club = query.get("clubid", [""])[0]
        if url.path == "/xc/fli/flights" and club == "167":
            pass  # the redirect target of club 167
        elif url.path != "/xc//fli/flights":
            return self.send(handler, 404, b"{}")
        try:
            paging = json.loads(query["navpars"][0])
            start, limit = paging["start"], paging["limit"]
            assert paging["sort"] == SORT and list(paging) == ["start", "sort", "limit"]
            assert isinstance(start, int) and isinstance(limit, int) and start >= 0 and limit > 0
            assert set(query) == {"navpars", "clubid"} and len(query["clubid"]) == 1
        except (AssertionError, KeyError, ValueError):
            return self.send(handler, 400, b'{"success":false,"message":"bad request"}')
        entry.update(club=club, start=start, limit=limit)
        if start == 0:
            self.refreshes[club] = self.refreshes.get(club, 0)+1
        refresh = self.refreshes.get(club, 0)
        if club == "161":
            return self.send(handler, 200, b"<html>Wartung</html>")
        if club in ("162", "172"):
            return self.send(handler, 200, b" "*400000, chunked=club == "172")
        if club == "163":
            return self.send(handler, 200, b'{"success":true,"data":[]}', pause=2.0)
        if club == "175":
            return self.send(handler, 404, b"<html>Not Found</html>")
        if club == "176":
            return self.send(handler, 403, b"<html>Forbidden</html>")
        if club == "181":
            time.sleep(0.4)  # a slow database: nothing at all for 8 s of device time
        if club in ("182", "183"):  # no answer in time / connection closed without one
            time.sleep(2.0 if club == "182" else 0)
            handler.close_connection = True
            return
        if club == "166":
            return self.send(handler, 200, b'{"success":false,"message":"Zu viele Anfragen"}')
        if club == "167" and url.path == "/xc//fli/flights":
            return self.send(handler, 301, b"", [
                ("Location", "https://api.dhv.de/xc/fli/flights?"+url.query)])
        if club == "174":
            return self.send(handler, 302, b"", [("Location", "http://api.dhv.de/xc/fli/flights")])
        if club == "160" and refresh > 1:
            return self.send(handler, 500, b"Internal Server Error")
        flights = sorted(self.clubs.get(club, []), key=lambda f: (
            f["FlightDate"], float(f["BestTaskPoints"] or -1)), reverse=True)
        if club == "154":  # a service that ignores the order by points
            flights.sort(key=lambda f: (f["FlightDate"], -float(f["BestTaskPoints"])), reverse=True)
        if club == "151":
            limit = min(limit, 10)  # a service that caps the page size
        body = {"success": True, "message": "", "data": flights[start:start+limit]}
        if club != "151":
            body["meta"] = {"totalCount": len(flights)}
        self.send(handler, 200, json.dumps(body).encode(), chunked=club == "169",
                  pause=0.4 if club == "184" else 0.0)
