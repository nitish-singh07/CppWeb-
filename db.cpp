#include <iostream>
#include <sstream>
#include <pqxx/pqxx>
#include "httplib.h"  // include the downloaded httplib

using namespace httplib;

std::string getHtmlFromDB() {
    std::stringstream html;

    try {
        pqxx::connection conn("dbname=cppdb user=cppuser password=cpp123 host=localhost port=5432");
        pqxx::work txn(conn);
        pqxx::result r = txn.exec("SELECT id, message FROM greetings");

        html << "<!DOCTYPE html><html><head><title>Greetings</title></head><body>";
        html << "<h2>Greetings from PostgreSQL</h2>";
        html << "<table border='1' cellpadding='8'><tr><th>ID</th><th>Message</th></tr>";

        for (const auto& row : r) {
            html << "<tr><td>" << row["id"].as<int>() << "</td><td>" << row["message"].c_str() << "</td></tr>";
        }

        html << "</table></body></html>";

        txn.commit();
    } catch (const std::exception& e) {
        html << "<p>Error: " << e.what() << "</p>";
    }

    return html.str();
}

int main() {
    Server svr;

    svr.Get("/", [](const Request& req, Response& res) {
        res.set_content(getHtmlFromDB(), "text/html");
    });

    std::cout << "Server is running at http://localhost:8080/" << std::endl;
    svr.listen("0.0.0.0", 8080);

    return 0;
}
