#pragma once
#include <QString>
#include <cmath>
#include <limits>
class Expression {
    QString str; int pos=0; double x; bool valid=true;
    bool take(QChar c){if(pos<str.size() && str[pos]==c){++pos;return true;}return false;}
    double atom(){
        if(take('(')){double n=sum();if(!take(')'))valid=false;return n;}
        if(pos<str.size()&&str[pos].isLetter()){
            int start=pos;while(pos<str.size()&&str[pos].isLetter())++pos;
            auto name=str.mid(start,pos-start);if(name=="x")return x;if(name=="pi")return 3.141592653589793;
            if(!take('(')){valid=false;return 0;}double n=sum();if(!take(')'))valid=false;
            if(name=="sin")return std::sin(n);if(name=="cos")return std::cos(n);if(name=="tan")return std::tan(n);
            if(name=="sqrt")return std::sqrt(n);if(name=="exp")return std::exp(n);if(name=="log")return std::log(n);if(name=="abs")return std::abs(n);
            valid=false;return 0;
        }
        int start=pos;while(pos<str.size() && (str[pos].isDigit()||str[pos]=='.'))++pos;
        bool ok;double v=str.mid(start,pos-start).toDouble(&ok);if(!ok)valid=false;return v;
    }
    double unary(){if(take('-'))return -unary();if(take('+'))return unary();double n=atom();return take('^')?std::pow(n,unary()):n;}
    double product(){double n=unary();while(pos<str.size()){if(take('*'))n*=unary();else if(take('/'))n/=unary();else break;}return n;}
    double sum(){double n=product();while(pos<str.size()){if(take('+'))n+=product();else if(take('-'))n-=product();else break;}return n;}
public:
    Expression(QString s,double v):str(s.remove(' ')),x(v){}
    double value(){if(str.size()>256)return NAN;double n=sum();return valid&&pos==str.size()?n:NAN;}
};
