#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <httplib.h>
#include <pqxx/pqxx>
#include <regex>

using namespace httplib;

pqxx::connection connect_db() {
        return pqxx::connection("dbname=cppdb user=cppuser password=cpp123 host=localhost port=5432");
}

// Utility to read HTML files
std::string load_html(const std::string& filepath) {
    std::ifstream file(filepath);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

int main() {
    Server svr;

      svr.set_payload_max_length(100 * 1024 * 1024);
    // Homepage
    svr.Get("/", [](const Request& req, Response& res) {
        res.set_content(load_html("frontend/home.html"), "text/html");
    });

    // Login page
    svr.Get("/login", [](const Request& req, Response& res) {
        res.set_content(load_html("frontend/login.html"), "text/html");
    });

    // Signup page
    svr.Get("/signup", [](const Request& req, Response& res) {
        res.set_content(load_html("frontend/signup.html"), "text/html");
    });
    svr.Get("/leaderboard", [](const Request& req, Response& res) {
        res.set_content(load_html("frontend/leaderboard.html"), "text/html");
    });

    // Handle signup
    svr.Post("/signup", [](const Request& req, Response& res) {
        try {
            auto username = req.get_param_value("username");
            auto password = req.get_param_value("password");

            pqxx::connection conn = connect_db();
            pqxx::work txn(conn);

            txn.exec_params("INSERT INTO users (username, password) VALUES ($1, $2)", username, password);
            txn.commit();

            res.set_redirect("/login");
        } catch (const std::exception& e) {
            res.set_content("Signup error: " + std::string(e.what()), "text/html");
        }
    });

    // Handle login
    svr.Post("/login", [](const Request& req, Response& res) {
        try {
            auto username = req.get_param_value("username");
            auto password = req.get_param_value("password");

            pqxx::connection conn = connect_db();
            pqxx::work txn(conn);

            pqxx::result r = txn.exec_params("SELECT id FROM users WHERE username = $1 AND password = $2", username, password);

            if (r.size() == 1) {
                int user_id = r[0][0].as<int>();
                res.set_redirect("/dashboard?user_id=" + std::to_string(user_id));
            } else {
                res.set_content("Invalid credentials.", "text/html");
            }
        } catch (const std::exception& e) {
            res.set_content("Login error: " + std::string(e.what()), "text/html");
        }
    });

   

// Dashboard page
svr.Get("/dashboard", [](const Request& req, Response& res) {
    std::string html = load_html("frontend/dashboard.html");

    std::string user_id = req.get_param_value("user_id");

    try {
        pqxx::connection conn = connect_db();
        pqxx::work txn(conn);

        // Fetch username
        pqxx::result user_res = txn.exec_params("SELECT username FROM users WHERE id = $1", user_id);
        std::string username = user_res.size() == 1 ? user_res[0]["username"].c_str() : "Unknown";

        // Fetch user's movies
        pqxx::result movies = txn.exec_params(
            "SELECT name, description, cover_url FROM movies WHERE user_id = $1",
            user_id
        );

        std::stringstream movie_list;
        for (auto row : movies) {
            std::string title = row["name"].c_str();
            std::string desc = row["description"].c_str();
            std::string image = row["cover_url"].c_str();

            movie_list << "<div style='border:1px solid gray; padding:10px; margin:10px'>";
            movie_list << "<h4>" << title << "</h4>";
            movie_list << "<img src='" << image << "' width='120'/><br/>";
            movie_list << "<p>" << desc << "</p>";
            movie_list << "</div>";
        }

        // Replace placeholders
        html = std::regex_replace(html, std::regex("\\{\\{USER_ID\\}\\}"), user_id);
        html = std::regex_replace(html, std::regex("\\{\\{USERNAME\\}\\}"), username);
        html = std::regex_replace(html, std::regex("\\{\\{MOVIE_LIST\\}\\}"), movie_list.str());

        res.set_content(html, "text/html");

    } catch (const std::exception& e) {
        std::cerr << "Dashboard error: " << e.what() << std::endl;
        res.status = 500;
        res.set_content("Internal Server Error", "text/plain");
    }
});



    
    // Upload movie
svr.Post("/add_movie", [](const Request& req, Response& res) {
    try {


        std::string raw_id = req.get_param_value("user_id");
        std::cout << "user_id raw: [" << raw_id << "]" << std::endl;

        int user_id = std::stoi(raw_id); // <-- Might crash if value is invalid

        std::string name = req.get_param_value("title");
        std::string description = req.get_param_value("description");
        std::string cover_url = req.get_param_value("image_url");

        std::cout << " name: " << name << std::endl;

        std::cout << "Image URL size: " << cover_url.size() << std::endl;

         pqxx::connection conn = connect_db();
            pqxx::work txn(conn);
        // pqxx::connection c("dbname=your_db_name user=your_user password=your_password");
        // pqxx::work txn(c);

        txn.exec_params(
            "INSERT INTO movies (user_id, name, description, cover_url, votes) VALUES ($1, $2, $3, $4, 0)",
            user_id, name, description, cover_url
        );
        txn.commit();



        res.set_redirect("/dashboard?user_id=" + std::to_string(user_id));

    } catch (const std::invalid_argument& e) {
        std::cerr << "Movie add error: stoi failed - invalid_argument\n";
        res.status = 400;
        res.set_content("Invalid user_id (not a number)", "text/plain");
    } catch (const std::exception& e) {
        std::cerr << "Movie add error: " << e.what() << std::endl;
        res.status = 500;
        res.set_content("Internal server error", "text/plain");
    }
});

svr.Get("/movie_summary", [](const Request& req, Response& res) {
    try {
        std::string user_id = req.get_param_value("user_id");

        pqxx::connection conn = connect_db();
        pqxx::work txn(conn);

        pqxx::result movie_result = txn.exec_params(
            "SELECT id, name, description, cover_url, votes FROM movies WHERE user_id = $1",
            user_id
        );

        pqxx::result summary_result = txn.exec_params(
            "SELECT COUNT(*) AS movie_count, COALESCE(SUM(votes), 0) AS total_votes FROM movies WHERE user_id = $1",
            user_id
        );
         pqxx::result ranking_result = txn.exec_params(R"(
            SELECT rank FROM (
                SELECT user_id,
                       COALESCE(SUM(votes), 0) AS total_votes,
                       RANK() OVER (ORDER BY COALESCE(SUM(votes), 0) DESC) AS rank
                FROM movies
                GROUP BY user_id
            ) AS ranked
            WHERE user_id = $1
        )", user_id);



        std::string json = "{";

        json += std::string("\"movie_count\":") + summary_result[0]["movie_count"].c_str() + ",";
        json += std::string("\"total_votes\":") + summary_result[0]["total_votes"].c_str() + ",";

         if (!ranking_result.empty()) {
            json += std::string("\"ranking\":") + ranking_result[0]["rank"].c_str() + ",";
        } else {
            json += "\"ranking\":null,";
        }


        json += "\"movies\":[";
        for (size_t i = 0; i < movie_result.size(); ++i) {
            if (i > 0) json += ",";
            json += "{";
            json += "\"id\":" + movie_result[i]["id"].as<std::string>() + ",";
            json += "\"name\":\"" + movie_result[i]["name"].as<std::string>() + "\",";
            json += "\"description\":\"" + movie_result[i]["description"].as<std::string>() + "\",";
            json += "\"cover_url\":\"" + movie_result[i]["cover_url"].as<std::string>() + "\",";
            json += "\"votes\":" + movie_result[i]["votes"].as<std::string>();
            json += "}";
        }
        json += "]";

        json += "}";

        res.set_content(json, "application/json");

    } catch (const std::exception& e) {
        std::cerr << "Error in /movie_summary: " << e.what() << std::endl;
        res.status = 500;
        res.set_content("{\"error\": \"Failed to fetch movie summary\"}", "application/json");
    }
});










    // Leaderboard page
svr.Get("/leaderboard_ranking", [](const Request& req, Response& res) {
    try {
        pqxx::connection conn = connect_db();
        pqxx::work txn(conn);

        pqxx::result leaderboard_result = txn.exec(
            "SELECT movies.id, movies.name, movies.description, movies.cover_url, movies.votes, "
            "movies.user_id, users.username "
            "FROM movies "
            "JOIN users ON movies.user_id = users.id "
            "ORDER BY votes DESC"
        );

        std::string json = "{";
        json += "\"movies\":[";

        for (size_t i = 0; i < leaderboard_result.size(); ++i) {
            if (i > 0) json += ",";

            json += "{";
            json += "\"id\":" + leaderboard_result[i]["id"].as<std::string>() + ",";
            json += "\"name\":\"" + leaderboard_result[i]["name"].as<std::string>() + "\",";
            json += "\"description\":\"" + leaderboard_result[i]["description"].as<std::string>() + "\",";
            json += "\"cover_url\":\"" + leaderboard_result[i]["cover_url"].as<std::string>() + "\",";
            json += "\"votes\":" + leaderboard_result[i]["votes"].as<std::string>() + ",";
            json += "\"user_id\":" + leaderboard_result[i]["user_id"].as<std::string>() + ",";
            json += "\"username\":\"" + leaderboard_result[i]["username"].as<std::string>() + "\"";
            json += "}";
        }

        json += "]";
        json += "}";

        res.set_content(json, "application/json");

    } catch (const std::exception& e) {
        std::cerr << "Error in /leaderboard: " << e.what() << std::endl;
        res.status = 500;
        res.set_content("{\"error\": \"Failed to fetch leaderboard\"}", "application/json");
    }
});



    // Handle voting
    svr.Post("/vote", [](const Request& req, Response& res) {
        try {
            int movie_id = std::stoi(req.get_param_value("movie_id"));

            pqxx::connection conn = connect_db();
            pqxx::work txn(conn);

            txn.exec_params("UPDATE movies SET votes = votes + 1 WHERE id = $1", movie_id);
            txn.commit();

            res.set_redirect("/leaderboard");
        } catch (const std::exception& e) {
            res.set_content("Voting error: " + std::string(e.what()), "text/html");
        }
    });

    std::cout << "Server running at http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);

    return 0;
}
